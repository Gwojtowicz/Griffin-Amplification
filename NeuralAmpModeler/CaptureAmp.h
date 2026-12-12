// CaptureAmp.h (1.85.2): a NAM capture run as an amp, the one implementation behind the AMP block,
// TUBE LAB's "AMP Capture" (the capture as the lab's preamp) and TUBE LAB 2's own capture.
//
// Per block: the input channels mixed to mono, an input gain ramped from the last block's value,
// the capture (or, with none loaded, the input as it is), then optionally the AMP block's noise gate
// and tone stack. A second "warming" capture can hear the same input without being heard (the A/B
// slot switch's pre-roll), so it's settled when it takes over.
//
// Real-time: no allocation, locks or virtual calls per sample. The buffers are sized by Reset; a
// host that sends a block bigger than it promised still works (the buffers grow once, as before).
// The captures, gate and tone stack belong to the caller: they're passed in per block, so a capture
// can be swapped (A/B, loading) between blocks without telling this class.
#pragma once

#include <algorithm>
#include <cstddef>
#include <vector>

template <typename Sample>
class CaptureAmp
{
public:
  // The extras after the capture, all optional (null = not run).
  template <typename Gate, typename Stack>
  struct Post
  {
    Gate* gate = nullptr; // Applies a gain computed from the chain's input (its trigger runs elsewhere)
    Stack* toneStack = nullptr;
  };

  void Reset(size_t maxFrames)
  {
    _Size(std::max<size_t>(maxFrames, 1));
    mGain = 1.0;
  }

  // Runs one block. `in`: numChannels (1 or 2, more are ignored) channels of numFrames; not modified.
  // `out`: the caller's mono buffer of at least numFrames, where the capture writes. `gainTo`: the
  // linear input gain, ramped across the block from the last block's. `capture` may be null (the
  // gained input is copied to `out`); `warming` may be null. Returns the mono result: `out`, or the
  // gate's or tone stack's own buffer.
  template <typename Model, typename Gate, typename Stack>
  Sample** Process(Sample* const* in, size_t numChannels, size_t numFrames, Sample* out, double gainTo,
                   Model* capture, Model* warming, const Post<Gate, Stack>& post)
  {
    if (numFrames == 0)
    {
      mOutPtr[0] = out;
      return mOutPtr;
    }
    _Size(numFrames); // (No-op unless the host broke its promised block size)
    const double gainFrom = mGain;
    const double step = gainTo - gainFrom;
    Sample* x = mIn.data();
    if (numChannels > 1)
      for (size_t s = 0; s < numFrames; s++)
        x[s] = 0.5 * (in[0][s] + in[1][s]) * (gainFrom + step * (double)(s + 1) / (double)numFrames);
    else
      for (size_t s = 0; s < numFrames; s++)
        x[s] = in[0][s] * (gainFrom + step * (double)(s + 1) / (double)numFrames);
    mGain = gainTo;

    mInPtr[0] = x;
    if (warming != nullptr)
    {
      mWarmPtr[0] = mWarmOut.data();
      warming->process(mInPtr, mWarmPtr, (int)numFrames);
    }
    mOutPtr[0] = out;
    if (capture != nullptr)
      capture->process(mInPtr, mOutPtr, (int)numFrames);
    else
      std::copy(x, x + numFrames, out);

    Sample** y = mOutPtr;
    if (post.gate != nullptr)
      y = post.gate->Process(y, 1, numFrames);
    if (post.toneStack != nullptr)
      y = post.toneStack->Process(y, 1, (int)numFrames);
    return y;
  }

  // The input gain the next block ramps from (e.g. 1.0 after a reset).
  double Gain() const { return mGain; }

private:
  void _Size(size_t n)
  {
    if (mIn.size() < n)
    {
      mIn.resize(n);
      mWarmOut.resize(n);
    }
  }

  std::vector<Sample> mIn, mWarmOut;
  Sample* mInPtr[1] = {};
  Sample* mWarmPtr[1] = {};
  Sample* mOutPtr[1] = {};
  double mGain = 1.0;
};
