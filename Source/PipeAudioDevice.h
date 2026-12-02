// SPDX-License-Identifier: GPLv3-or-later
// Pipe input for headless use (kb9gxk fork, --input-pipe): the audio to send arrives on standard
// input as interleaved 32-bit float little-endian samples at 48 kHz, so another program (JPPS
// Continuo) can feed SonoBus without any sound card or virtual audio driver. There are no real
// outputs: whatever SonoBus would play is dropped. When standard input closes, SonoBus quits.

#pragma once

#include <JuceHeader.h>

#if JUCE_WINDOWS
 #include <windows.h>
#else
 #include <unistd.h>
 #include <cerrno>
#endif

namespace PipeAudio {

static constexpr const char* pipeTypeName = "Pipe";
static constexpr const char* pipeDeviceName = "Standard input";
static constexpr double sampleRate = 48000.0;

/** Reads exactly `len` bytes from standard input; false on end of input or error. */
inline bool readStdin (char* dst, size_t len)
{
    while (len > 0)
    {
#if JUCE_WINDOWS
        DWORD got = 0;
        DWORD want = (DWORD) jmin (len, (size_t) (1 << 20));
        if (! ReadFile (GetStdHandle (STD_INPUT_HANDLE), dst, want, &got, nullptr) || got == 0)
            return false;
#else
        auto got = ::read (0, dst, len);
        if (got < 0 && errno == EINTR)
            continue;
        if (got <= 0)
            return false;
#endif
        dst += got;
        len -= (size_t) got;
    }
    return true;
}

class Device : public AudioIODevice, private Thread
{
public:
    explicit Device (int numInputs)
        : AudioIODevice (pipeDeviceName, pipeTypeName), Thread ("pipe input"), numIns (jmax (1, numInputs))
    {
    }

    ~Device() override { close(); }

    StringArray getOutputChannelNames() override { return { "Out 1", "Out 2" }; }

    StringArray getInputChannelNames() override
    {
        StringArray names;
        for (int i = 0; i < numIns; ++i)
            names.add ("In " + String (i + 1));
        return names;
    }

    Array<double> getAvailableSampleRates() override { return { sampleRate }; }
    Array<int> getAvailableBufferSizes() override { return { 128, 256, 480, 512, 1024 }; }
    int getDefaultBufferSize() override { return 256; }

    String open (const BigInteger& inputChannels, const BigInteger& outputChannels,
                 double /*rate*/, int bufferSizeSamples) override
    {
        close();
        activeIns = inputChannels;
        activeIns.setRange (numIns, jmax (0, activeIns.getHighestBit() + 1 - numIns), false);
        activeOuts = outputChannels;
        activeOuts.setRange (2, jmax (0, activeOuts.getHighestBit() + 1 - 2), false);
        bufferSize = bufferSizeSamples > 0 ? bufferSizeSamples : getDefaultBufferSize();
        isOpenFlag = true;
        return {};
    }

    void close() override
    {
        stop();
        isOpenFlag = false;
    }

    bool isOpen() override { return isOpenFlag; }

    void start (AudioIODeviceCallback* cb) override
    {
        if (! isOpenFlag || cb == nullptr)
            return;
        stop();
        cb->audioDeviceAboutToStart (this);
        {
            const ScopedLock sl (lock);
            callback = cb;
        }
        playing = true;
        startThread (Thread::Priority::highest);
    }

    void stop() override
    {
        AudioIODeviceCallback* old = nullptr;
        {
            const ScopedLock sl (lock);
            old = callback;
            callback = nullptr;
        }
        playing = false;
        signalThreadShouldExit();
        // The reader may be blocked waiting for input: it stops at the next block or when input ends.
        stopThread (200);
        if (old != nullptr)
            old->audioDeviceStopped();
    }

    bool isPlaying() override { return playing; }
    String getLastError() override { return {}; }
    int getCurrentBufferSizeSamples() override { return bufferSize; }
    double getCurrentSampleRate() override { return sampleRate; }
    int getCurrentBitDepth() override { return 32; }
    BigInteger getActiveOutputChannels() const override { return activeOuts; }
    BigInteger getActiveInputChannels() const override { return activeIns; }
    int getOutputLatencyInSamples() override { return 0; }
    int getInputLatencyInSamples() override { return 0; }

private:
    void run() override
    {
        const int frames = bufferSize;
        HeapBlock<float> interleaved ((size_t) (frames * numIns));
        AudioBuffer<float> ins (jmax (1, activeIns.countNumberOfSetBits()), frames);
        AudioBuffer<float> outs (jmax (1, activeOuts.countNumberOfSetBits()), frames);
        Array<int> inMap;
        for (int ch = 0; ch < numIns; ++ch)
            if (activeIns[ch])
                inMap.add (ch);

        while (! threadShouldExit())
        {
            if (! readStdin (reinterpret_cast<char*> (interleaved.get()), sizeof (float) * (size_t) (frames * numIns)))
            {
                std::cerr << "Pipe input ended, quitting" << std::endl;
                MessageManager::callAsync ([] { JUCEApplicationBase::quit(); });
                return;
            }

            for (int i = 0; i < inMap.size(); ++i)
            {
                auto* dst = ins.getWritePointer (i);
                const int src = inMap[i];
                for (int f = 0; f < frames; ++f)
                    dst[f] = interleaved[f * numIns + src];
            }
            outs.clear();

            const ScopedLock sl (lock);
            if (callback != nullptr)
                callback->audioDeviceIOCallbackWithContext (ins.getArrayOfReadPointers(), inMap.size(),
                                                            outs.getArrayOfWritePointers(), activeOuts.countNumberOfSetBits(),
                                                            frames, {});
        }
    }

    const int numIns;
    BigInteger activeIns, activeOuts;
    int bufferSize = 256;
    bool isOpenFlag = false;
    std::atomic<bool> playing { false };
    CriticalSection lock;
    AudioIODeviceCallback* callback = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Device)
};

class Type : public AudioIODeviceType
{
public:
    explicit Type (int numInputs) : AudioIODeviceType (pipeTypeName), numIns (numInputs) {}

    void scanForDevices() override {}
    StringArray getDeviceNames (bool) const override { return { pipeDeviceName }; }
    int getDefaultDeviceIndex (bool) const override { return 0; }
    int getIndexOfDevice (AudioIODevice* d, bool) const override { return d != nullptr ? 0 : -1; }
    bool hasSeparateInputsAndOutputs() const override { return false; }

    AudioIODevice* createDevice (const String& out, const String& in) override
    {
        if (out == pipeDeviceName || in == pipeDeviceName || (out.isEmpty() && in.isEmpty()))
            return new Device (numIns);
        return nullptr;
    }

private:
    const int numIns;
};

} // namespace PipeAudio
