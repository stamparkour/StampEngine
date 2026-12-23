#ifndef STAMP_TASK_MUTEX_H
#define STAMP_TASK_MUTEX_H

#include <stamp/core/assert.h>
#include <stamp/task/semaphore.h>
#include <stamp/task/coroutine.h>

// this semaphore guarantees dequeing in the order of acquiring

// TODO: optimize binary_semaphore

namespace stamp::task {
	class co_mutex {
		co_binary_semaphore lock_v{1};
	public:
		co_mutex() = default;

		auto lock() { return lock_v.acquire(); }
		auto try_lock() { return lock_v.try_acquire(); }
		auto unlock() { return lock_v.release(); }
	};
	class co_shared_mutex {
		std::size_t count_v = 0;
		co_binary_semaphore count_lock_v{1};
		co_binary_semaphore write_lock_v{1};
	public:
		co_shared_mutex() = default;

		auto lock() { return write_lock_v.acquire(); }
		auto try_lock() { return write_lock_v.try_acquire(); }
		auto unlock() { return write_lock_v.release(); }
		coroutine<void> lock_shared() {
			co_await count_lock_v.acquire();
			if (++count_v == 1) {
				co_await write_lock_v.acquire();
			}
			co_await count_lock_v.release();
		}
		coroutine<bool> try_lock_shared() {
			if (!co_await count_lock_v.try_acquire()) {
				co_return false;
			}
			if (count_v == 0) {
				if (!co_await write_lock_v.try_acquire()) {
					co_await count_lock_v.release();
					co_return false;
				}
			}
			++count_v;
			co_await count_lock_v.release();
			co_return true;
		}
		coroutine<void> unlock_shared() {
			co_await count_lock_v.acquire();
			if (--count_v == 0) {
				co_await write_lock_v.release();
			}
			co_await count_lock_v.release();
		}
	};
}

#endif // STAMP_TASK_MUTEX_H