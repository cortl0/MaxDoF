// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <atomic>
#include <cstddef>

namespace MaxDoF::Common::Tools
{
    template <typename T, std::size_t Capacity>
    class SpscRingBuffer
    {
        static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of 2");

    public:
        bool Push(const T& item) noexcept
        {
            const size_t head = mHead.load(std::memory_order_relaxed);
            const size_t next = (head + 1) & (Capacity - 1);
            if (next == mTail.load(std::memory_order_acquire))
                return false; // Очередь переполнена

            mBuffer[head] = item;
            mHead.store(next, std::memory_order_release);
            return true;
        }

        bool Pop(T& item) noexcept
        {
            const size_t tail = mTail.load(std::memory_order_relaxed);
            if (tail == mHead.load(std::memory_order_acquire))
                return false; // Пусто

            item = mBuffer[tail];
            mTail.store((tail + 1) & (Capacity - 1), std::memory_order_release);
            return true;
        }

        void Clear() noexcept
        {
            mTail.store(mHead.load(std::memory_order_acquire), std::memory_order_release);
        }

    private:
        std::array<T, Capacity> mBuffer{};
        alignas(64) std::atomic<size_t> mHead{0};
        alignas(64) std::atomic<size_t> mTail{0};
    };
}
