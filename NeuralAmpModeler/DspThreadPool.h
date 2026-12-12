#pragma once

// EXTENDED DSP's worker threads (1.81.0): blocks stacked in one grid column don't depend on each other,
// so the audio thread can hand some of them to other cores and run the rest itself.
//
// Real-time rules: Run() never allocates, locks or waits on the OS. The audio thread publishes a batch
// of tasks and works through them alongside the workers; tasks are claimed with a compare-and-swap on a
// counter tagged with the batch's generation, so a worker still finishing an older batch can never claim
// a task of the next one. The audio thread then spins (briefly: it only waits for tasks already being run)
// until every task is done. Workers run at the "Pro Audio" scheduling priority (as the audio thread
// does) and sleep, each on its own wake word, until a batch needs them: a batch wakes only as many
// workers as it has tasks beyond the caller's own. A worker spins for the next batch (instead of
// going back to sleep) only when the caller says one follows straight away; otherwise it would spin
// through whatever serial work comes next (an AMP column takes far longer than the spin), which cost
// a whole core's worth of time slices for nothing (1.92.2).

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <thread>
#include <vector>

#ifdef _WIN32
  #ifndef WIN32_LEAN_AND_MEAN
    #define WIN32_LEAN_AND_MEAN
  #endif
  #include <windows.h>
#endif
#include <immintrin.h>

namespace dsppool
{
class ThreadPool
{
public:
  ThreadPool() = default;
  ThreadPool(const ThreadPool&) = delete;
  ThreadPool& operator=(const ThreadPool&) = delete;
  ~ThreadPool() { Stop(); }

  // Starts up to numWorkers threads (at most kMaxWorkers; call off the audio thread). Threads already
  // running are kept.
  void Start(int numWorkers)
  {
    numWorkers = std::min(numWorkers, kMaxWorkers);
    while ((int)mThreads.size() < numWorkers)
    {
      const int idx = (int)mThreads.size();
      mThreads.emplace_back([this, idx]() { _Worker(idx); });
      mNumStarted.store((int)mThreads.size(), std::memory_order_release);
    }
  }

  void Stop()
  {
    if (mThreads.empty())
      return;
    mQuit.store(true, std::memory_order_seq_cst);
    const uint32_t gen = mGen.fetch_add(1, std::memory_order_acq_rel) + 1;
    for (size_t w = 0; w < mThreads.size(); w++)
    {
      mWake[w].gen.store(gen, std::memory_order_seq_cst);
      mWake[w].gen.notify_one();
    }
    for (auto& t : mThreads)
      if (t.joinable())
        t.join();
    mThreads.clear();
    mNumStarted.store(0, std::memory_order_release);
    mQuit.store(false, std::memory_order_release);
  }

  int NumThreads() const { return mNumStarted.load(std::memory_order_acquire); }

  // How many of the started workers join in (the rest stay asleep). Any thread may set it.
  void SetActiveWorkers(int n) { mActive.store(n, std::memory_order_release); }
  int ActiveWorkers() const
  {
    const int n = mActive.load(std::memory_order_acquire);
    const int started = NumThreads();
    return n < started ? n : started;
  }

  // Runs f(task, slot) for task = 0..numTasks-1, on the calling thread (slot 0) and the active workers
  // (slots 1..), and returns once all are done. Audio thread only; not re-entrant.
  // anotherBatchNext: the caller will call Run again within microseconds (the next grid column is
  // parallel too), so the workers wait for it spinning rather than going back to sleep.
  template <typename F>
  void Run(int numTasks, F& f, bool anotherBatchNext = false)
  {
    if (numTasks <= 0)
      return;
    if (ActiveWorkers() == 0 || numTasks == 1)
    {
      for (int t = 0; t < numTasks; t++)
        f(t, 0);
      return;
    }
    mCtx = &f;
    mFn = [](void* ctx, int task, int slot) { (*static_cast<F*>(ctx))(task, slot); };
    mNumTasks.store(numTasks, std::memory_order_relaxed);
    // Only as many workers as there are tasks beyond the caller's own: the rest stay asleep (a spinning
    // worker can share a physical core with the audio thread and slow it down).
    const int wanted = std::min(numTasks - 1, ActiveWorkers());
    mSpinAfter.store(anotherBatchNext, std::memory_order_relaxed);
    mDone.store(0, std::memory_order_relaxed);
    const uint32_t gen = mGen.load(std::memory_order_relaxed) + 1;
    mGen.store(gen, std::memory_order_relaxed);
    mWork.store((uint64_t)gen << 32, std::memory_order_release);
    // Wake only the workers this batch needs. (seq_cst store, then load: pairs with the worker's
    // sleeping store and re-check, so either it sees the new batch or the batch sees it asleep.)
    for (int w = 0; w < wanted; w++)
    {
      mWake[w].gen.store(gen, std::memory_order_seq_cst);
      if (mWake[w].sleeping.load(std::memory_order_seq_cst))
        mWake[w].gen.notify_one();
    }
    // Work alongside the workers.
    _Drain(gen, 0);
    // Wait for tasks claimed by workers that are still running.
    while (mDone.load(std::memory_order_acquire) < numTasks)
      _mm_pause();
  }

private:
  // Claims and runs tasks of batch `gen` until none are left.
  void _Drain(uint32_t gen, int slot)
  {
    for (;;)
    {
      uint64_t w = mWork.load(std::memory_order_acquire);
      for (;;)
      {
        if ((uint32_t)(w >> 32) != gen || (int)(uint32_t)w >= mNumTasks.load(std::memory_order_relaxed))
          return;
        if (mWork.compare_exchange_weak(w, w + 1, std::memory_order_acq_rel, std::memory_order_acquire))
          break;
      }
      const int task = (int)(uint32_t)w;
      mFn(mCtx, task, slot);
      mDone.fetch_add(1, std::memory_order_acq_rel);
    }
  }

  void _Worker(int idx)
  {
#ifdef _WIN32
    // The audio thread's scheduling class, so a worker holding a task isn't pre-empted by ordinary work.
    bool mmcss = false;
    if (HMODULE avrt = LoadLibraryA("avrt.dll"))
    {
      using AvSetFn = HANDLE(WINAPI*)(LPCWSTR, LPDWORD);
      if (auto avSet = (AvSetFn)(void*)GetProcAddress(avrt, "AvSetMmThreadCharacteristicsW"))
      {
        DWORD taskIndex = 0;
        mmcss = avSet(L"Pro Audio", &taskIndex) != nullptr;
      }
    }
    if (!mmcss)
      SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
#endif
    // Denormals flushed to zero (FTZ + DAZ), as on the audio thread: the control register is per thread.
    _mm_setcsr(_mm_getcsr() | 0x8040);

    WakeWord& me = mWake[idx];
    uint32_t seen = me.gen.load(std::memory_order_acquire);
    bool spin = false; // the last batch said another follows straight away
    for (;;)
    {
      uint32_t g;
      int spins = spin ? 0 : kSpinIters;
      while ((g = me.gen.load(std::memory_order_acquire)) == seen)
      {
        if (++spins < kSpinIters)
          _mm_pause();
        else
        {
          me.sleeping.store(true, std::memory_order_seq_cst);
          // Re-checked after saying it sleeps, so a batch published in between isn't missed.
          if (me.gen.load(std::memory_order_seq_cst) == seen)
            me.gen.wait(seen, std::memory_order_acquire);
          me.sleeping.store(false, std::memory_order_relaxed);
          spins = 0;
        }
      }
      seen = g;
      if (mQuit.load(std::memory_order_seq_cst))
        return;
      _Drain(g, idx + 1);
      spin = mSpinAfter.load(std::memory_order_relaxed);
    }
  }

  static constexpr int kMaxWorkers = 31;
  // About 100-200 microseconds of spinning: long enough to bridge the gap between two parallel
  // columns in a row (only gathering and mixing their inputs), used only when the caller says one follows.
  static constexpr int kSpinIters = 3000;

  // One per worker, on its own cache line: the batch generation that last wanted it, and whether it is
  // asleep (so a batch calls the OS to wake only a worker that needs it).
  struct alignas(64) WakeWord
  {
    std::atomic<uint32_t> gen{0};
    std::atomic<bool> sleeping{false};
  };
  WakeWord mWake[kMaxWorkers];

  std::vector<std::thread> mThreads;
  std::atomic<uint32_t> mGen{0};
  std::atomic<uint64_t> mWork{0}; // batch generation << 32 | next task
  std::atomic<int> mDone{0};
  std::atomic<int> mActive{0};
  std::atomic<bool> mSpinAfter{false}; // the current batch's anotherBatchNext
  std::atomic<bool> mQuit{false};
  std::atomic<int> mNumStarted{0}; // mThreads.size(), readable from the audio thread
  void* mCtx = nullptr;
  void (*mFn)(void*, int, int) = nullptr;
  std::atomic<int> mNumTasks{0};
};
} // namespace dsppool
