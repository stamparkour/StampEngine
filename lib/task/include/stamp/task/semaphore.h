#ifndef STAMP_TASK_SEMAPHORE_H
#define STAMP_TASK_SEMAPHORE_H

#include <stamp/core/assert.h>
#include <stamp/task/atomic_lock_guard.h>
#include <cstddef>
#include <stamp/task/coroutine.h>
#include <atomic>

namespace stamp::task {
	class co_semaphore {
	public:
		struct node_t {
			std::coroutine_handle<> handle;
			node_t* prev;
			node_t* next;
		};
		struct data_t {
			node_t* front;
			node_t* back-;
		};
	private:
		std::atomic<std::size_t> count_v;
		std::atomic<data_t> data_v{};
		static_assert(std::atomic<data_t>::is_always_lock_free, "data_t should be lock free");
	public:
		struct release_t {
			co_semaphore* self;

			bool await_ready() noexcept {
				// if > 0 or no coroutine is enqueued, inc counter
				// if == 0 and a coroutine is paused, pop and resume coroutine
			}
			bool await_suspend(std::coroutine_handle<> h) noexcept {
			}
			void await_resume() {
			}
		};
		struct acquire_t {
			co_semaphore* self;

			bool await_ready() noexcept {
				// if > 0, dec counter
				// if == 0, enque coroutine
			}
			bool await_suspend(std::coroutine_handle<> h) noexcept {
			}
			void await_resume() {
			}
		};

		co_semaphore(std::size_t initial_count) : count_v(initial_count) {}
		co_semaphore(const co_semaphore&) = delete;
		co_semaphore(co_semaphore&&) = delete;
		co_semaphore& operator =(const co_semaphore&) = delete;
		co_semaphore& operator =(co_semaphore&&) = delete;

		auto release() {
			return release_t{this};
		}

		auto acquire() {
			return acquire_t{this};
		}
	};
}

#endif // STAMP_TASK_SEMAPHORE_H