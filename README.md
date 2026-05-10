# SPSCQueue

A small, fast single-producer/single-consumer queue for C++20.

This is mostly a learning project for tinkering with threading, dispatching work, atomics, and cache-aware data structures. It is intentionally minimal, but still useful when you need a fixed-capacity queue between one producer thread and one consumer thread.

## Usage

```cpp
#include "SPSCQueue.h"

SPSCQueue<int, 1024> queue;

queue.push(42);

if (auto* value = queue.front()) {
    // use *value
    queue.pop();
}
```

`Capacity` must be a power of two and at least 2.

## License

MIT. Use it freely.
