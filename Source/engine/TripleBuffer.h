#pragma once

#include <array>
#include <atomic>

namespace rgpe
{

// Lock-free triple buffer: one writer thread, one reader thread (the audio thread).
// The writer fills getWriteBuffer() completely, then calls publish(). The reader calls read(),
// which returns the newest published buffer. Neither side ever waits or sees a half-written buffer.
template <typename T>
class TripleBuffer
{
public:
    // Fills all three slots, so read() is valid before the first publish()
    void initialiseAll (const T& value)
    {
        for (auto& s : slots)
            s = value;
    }

    T& getWriteBuffer() noexcept { return slots[(size_t) back]; }

    void publish() noexcept
    {
        back = middle.exchange (back | dirtyFlag, std::memory_order_acq_rel) & indexMask;
    }

    const T& read() noexcept
    {
        if (middle.load (std::memory_order_relaxed) & dirtyFlag)
            front = middle.exchange (front, std::memory_order_acq_rel) & indexMask;

        return slots[(size_t) front];
    }

private:
    static constexpr int dirtyFlag = 4;
    static constexpr int indexMask = 3;

    std::array<T, 3> slots {};
    int back = 0;                    // writer only
    std::atomic<int> middle { 1 };   // shared
    int front = 2;                   // reader only
};

} // namespace rgpe
