#pragma once

#include <atomic>
#include <cassert>
#include <limits>
#include <new>
#include <type_traits>
#include <utility>

template <typename T, size_t Capacity>
    requires(Capacity >= 2 && (Capacity & (Capacity - 1)) == 0 && Capacity <= (std::numeric_limits<size_t>::max() / 2))
class SPSCQueue {
  public:
    SPSCQueue()
        : storage_{static_cast<T*>(
              ::operator new[](sizeof(T) * (Capacity + 2 * kPadding), std::align_val_t(kCacheLineSize)))},
          slots_{storage_ + kPadding} {
    }

    ~SPSCQueue() {
        size_t head = head_.load(std::memory_order_relaxed);
        const size_t tail = tail_.load(std::memory_order_relaxed);

        while (head != tail) {
            slots_[head & kCapBitmask].~T();
            ++head;
        }

        ::operator delete[](storage_, std::align_val_t(kCacheLineSize));
    }

    SPSCQueue(const SPSCQueue&) = delete;
    SPSCQueue& operator=(const SPSCQueue&) = delete;
    SPSCQueue(SPSCQueue&&) = delete;
    SPSCQueue& operator=(SPSCQueue&&) = delete;

    template <typename... Args>
    void emplace(Args&&... args) noexcept(std::is_nothrow_constructible_v<T, Args&&...>) {
        static_assert(std::is_constructible_v<T, Args&&...>, "Must be constructible from args");
        size_t tail = tail_.load(std::memory_order_relaxed);
        while (tail - cachedHead_ == Capacity) {
            cachedHead_ = head_.load(std::memory_order_acquire);
        }
        new (&slots_[tail & kCapBitmask]) T(std::forward<Args>(args)...);
        tail_.store(tail + 1, std::memory_order_release);
    }

    T* front() noexcept {
        size_t head = head_.load(std::memory_order_relaxed);

        if (head == cachedTail_) {
            cachedTail_ = tail_.load(std::memory_order_acquire);
            if (head == cachedTail_) {
                return nullptr;
            }
        }

        return &slots_[head & kCapBitmask];
    }

    void pop() noexcept {
        static_assert(std::is_nothrow_destructible_v<T>, "Elements' destructors mustn't throw");
        size_t head = head_.load(std::memory_order_relaxed);

        slots_[head & kCapBitmask].~T();
        head_.store(head + 1, std::memory_order_release);
    }

    template <typename... Args>
    bool try_emplace(Args&&... args) noexcept(std::is_nothrow_constructible_v<T, Args&&...>) {
        static_assert(std::is_constructible_v<T, Args&&...>, "Must be constructible from args");
        size_t tail = tail_.load(std::memory_order_relaxed);
        if (tail - cachedHead_ == Capacity) {
            cachedHead_ = head_.load(std::memory_order_acquire);
            if (tail - cachedHead_ == Capacity) {
                return false;
            }
        }
        new (&slots_[tail & kCapBitmask]) T(std::forward<Args>(args)...);
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    void push(const T& value) noexcept(std::is_nothrow_copy_constructible_v<T>) {
        static_assert(std::is_copy_constructible_v<T>, "Must be copy constructible");
        emplace(value);
    }

    void push(T&& value) noexcept(std::is_nothrow_move_constructible_v<T>) {
        static_assert(std::is_move_constructible_v<T>, "Must be move constructible");
        emplace(std::move(value));
    }

    bool try_push(const T& value) noexcept(std::is_nothrow_copy_constructible_v<T>) {
        static_assert(std::is_copy_constructible_v<T>, "Must be copy constructible");
        return try_emplace(value);
    }

    bool try_push(T&& value) noexcept(std::is_nothrow_move_constructible_v<T>) {
        static_assert(std::is_move_constructible_v<T>, "Must be move constructible");
        return try_emplace(std::move(value));
    }

    size_t size() const noexcept {
        return tail_.load(std::memory_order_acquire) - head_.load(std::memory_order_acquire);
    }

    bool empty() const noexcept {
        return size() == 0;
    }

    static constexpr size_t capacity() noexcept {
        return Capacity;
    }

  private:
    static constexpr size_t kCacheLineSize = std::hardware_destructive_interference_size;
    static constexpr size_t kCapBitmask = Capacity - 1;
    static constexpr size_t kPadding = (kCacheLineSize - 1) / sizeof(T) + 1;

    alignas(kCacheLineSize) std::atomic<size_t> tail_ = 0;
    size_t cachedHead_ = 0;
    alignas(kCacheLineSize) std::atomic<size_t> head_ = 0;
    size_t cachedTail_ = 0;
    alignas(kCacheLineSize) T* storage_;
    alignas(kCacheLineSize) T* slots_;
};
