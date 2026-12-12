#pragma once

// StagedSwap (1.88.2): hands a DSP object (a capture model, an IR, or a bundle of them) built on the UI side to the
// audio thread, without locks, and without the audio thread ever allocating or freeing anything.
//
//   UI side:    Post(value)        a finished value (e.g. a unique_ptr, where null means "clear")
//   audio side: Take(apply)        at the start of a block: apply(value) moves the value into the live state and
//                                  moves what it replaces back into `value`
//   UI side:    Collect()          (OnIdle, and every Post) frees what the audio thread let go of
//
// Rules this keeps:
// * One value in flight at a time. Posting again before the audio thread took the last one replaces it (the
//   superseded one is freed on the UI side), so only the newest choice ever plays.
// * What was live goes back to the UI side in the same box the new value came in, and is freed there. Until the
//   UI side has collected it, the next value waits (one idle tick at most), so the audio thread never frees.
// * Waiting() tells the audio thread something is posted, so it can fade out before taking it.
// * Both sides may be one thread (offline rendering, or a reset while audio is stopped): it still works.
//
// Threads: one posting thread and one taking thread at a time. Collect() is safe from any thread.

#include <atomic>
#include <memory>
#include <utility>

template <typename T>
class StagedSwap
{
public:
  StagedSwap() = default;
  StagedSwap(const StagedSwap&) = delete;
  StagedSwap& operator=(const StagedSwap&) = delete;
  ~StagedSwap()
  {
    delete mPending.exchange(nullptr);
    delete mRetired.exchange(nullptr);
  }

  // UI side. `value` goes live at the audio thread's next Take().
  void Post(T value)
  {
    Collect();
    delete mPending.exchange(new Box{std::move(value)}); // A superseded post: nobody else has seen it.
  }

  // Frees the value the audio thread retired, if any.
  void Collect() { delete mRetired.exchange(nullptr); }

  // Either side: whether a posted value is waiting to be taken.
  bool Waiting() const { return mPending.load() != nullptr; }

  // Audio side. If a value is waiting (and the last retired one has been collected): apply(T& value) swaps it
  // into the live state, and whatever `value` holds afterwards is retired to the UI side. Returns whether it
  // ran.
  template <typename Apply>
  bool Take(Apply&& apply)
  {
    if (mRetired.load() != nullptr)
      return false;
    Box* box = mPending.exchange(nullptr);
    if (box == nullptr)
      return false;
    apply(box->value);
    mRetired.store(box);
    return true;
  }

  // Audio side, for a single owning pointer: the posted one becomes `live` (null clears it).
  template <typename P>
  bool TakeInto(P& live)
  {
    return Take([&live](T& value) { std::swap(value, live); });
  }

private:
  struct Box
  {
    T value;
  };
  std::atomic<Box*> mPending{nullptr};
  std::atomic<Box*> mRetired{nullptr};
};
