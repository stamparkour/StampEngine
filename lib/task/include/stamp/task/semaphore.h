#ifndef STAMP_TASK_SEMAPHORE_H
#define STAMP_TASK_SEMAPHORE_H

#include <stamp/core/assert.h>
#include <cstddef>
#include <atomic>
#include <limits> 

// this semaphore guarantees dequeing in the order of acquiring

// TODO: optimize binary_semaphore

namespace stamp::task {
	template<size_t MinimumMaxValue = std::numeric_limits<std::ptrdiff_t>::max()>
	class co_semaphore {
	public:
		struct node_t {
			std::coroutine_handle<> handle;
			std::atomic<node_t*> next;
		};
		struct alignas(16) data_t {
			node_t* front;
			node_t* back;
		};
	private:
		std::atomic<std::ptrdiff_t> count_v;
		data_t data_v{};
		static_assert(std::atomic_ref<data_t>::is_always_lock_free, "data_t should be lock free");
	public:
		struct release_t {
			co_semaphore* self;

			bool await_ready() noexcept {
				std::coroutine_handle<> next_handle{};
				// if > 0 or no coroutine is enqueued, inc counter
				// if == 0 and a coroutine is paused, pop and resume coroutine
				std::ptrdiff_t v = self->count_v.fetch_add(1);
				// if there is an element to dequeue:
				if (v >= 0) return true;

				// pop front
				// cases:
				// 1. back is null -> a node is being pushed to the queue. retry.
				// 2. front is null, back is not -> another release is being executed. retry.
				// 3. front == back -> one node to dequeue. no need to ensure object deletion order. set front and back to null
				// 4. front != back -> need to ensure object deletion order. set front to null.
				//		case:
				//			i. front.next == null. node is being queued. retry.
				//			ii. front.next != null. node is good to dequeue.
				//		set front to tmp.next

				data_t e{nullptr, nullptr}, d{nullptr, nullptr};
				e = std::atomic_ref{self->data_v}.load();
				// case 1,2. setup case 3,4
				while (true) {
					if (e.back == nullptr || e.front == nullptr) {
						e = std::atomic_ref{self->data_v}.load();
						continue;
					}
					d = {nullptr, e.back != e.front ? e.back : nullptr};
					if (std::atomic_ref{self->data_v}.compare_exchange_weak(e, d)) break;
				}
				// case 3
				if (e.front == e.back) {
					stamp::core::s_assert(e.front->next == nullptr);
					next_handle = e.front->handle;
				}
				// case 4. scope owns e.front node
				else {
					node_t* front_p = e.front;
					node_t* next_node_p;
					do {
						next_node_p = front_p->next.load();
					} while (next_node_p == nullptr);

					do {
						d = e;
						d.front = next_node_p;
					} while (!std::atomic_ref{self->data_v}.compare_exchange_weak(e, d));
					// queue should be valid after this point

					next_handle = front_p->handle;
				}
				stamp::core::s_assert((bool)next_handle);
				next_handle.resume();

				return true; // never pause
			}
			void await_suspend(std::coroutine_handle<> h) noexcept {}
			void await_resume() {}
		};
		struct acquire_t {
			co_semaphore* self;
			node_t node{};

			bool await_ready() noexcept {
				// if > 0, dec counter
				// if == 0, enque coroutine
				std::ptrdiff_t v = self->count_v.fetch_sub(1);
				return v > 0; // return false when the coroutine is paused
			}
			void await_suspend(std::coroutine_handle<> h) noexcept {
				node.handle = h;
				data_t e{nullptr, nullptr}, d{&node, &node};
				node_t* back_tmp = nullptr;

				// case: 
				// 1. back == nullptr -> all good to enqueue and set node.
				// 2. back != nullptr -> set node to back, then set old back's next to my node.

				while (!std::atomic_ref{self->data_v}.compare_exchange_weak(e, d)) {
					if (e.back == nullptr) {
						d = {&node, &node};
						back_tmp = nullptr;
					}
					else {
						// push back
						back_tmp = e.back;
						d.back = &node;
						d.front = e.front;
					}
					stamp::core::s_assert(back_tmp != &node);
				}
				if (back_tmp != nullptr) {
					back_tmp->next.store(&node);
				}

			}
			void await_resume() {}
		};
		struct try_acquire_t {
			co_semaphore* self;
			node_t node{};
			bool success;

			bool await_ready() noexcept {
				std::ptrdiff_t e = 0, d = 0;
				while (!self->count_v.compare_exchange_weak(e, d)) {
					d = e > 0 ? e - 1 : 0;
				}
				success = e > 0;
				return true;
			}
			void await_suspend(std::coroutine_handle<> h) noexcept {}
			bool await_resume() {
				return success;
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
		auto try_acquire() {
			return try_acquire_t{this};
		}
	};

	using co_binary_semaphore = co_semaphore<1>;
}

#endif // STAMP_TASK_SEMAPHORE_H