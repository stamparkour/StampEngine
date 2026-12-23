#include <gtest/gtest.h>
#include <stamp/task/task.h>
#include <stdexcept>
#include <stamp/reflect/print_type.h>
#include <chrono>

using namespace stamp::task;

// test coroutine multithreading
// test task_queue
// test timer_task_queue
// test thread_pool
// test co_lock


coroutine<void> noop_coroutine() {
	co_return;
}
coroutine<int> return_coroutine() {
	co_return 1;
}
coroutine<void> throw_coroutine() {
	throw std::runtime_error("runtime error");
	co_return;
}
template<typename Awaitable> requires awaitable_c<std::remove_cvref_t<Awaitable>>
coroutine<void> co_await_coroutine(Awaitable&& target) {
	co_await std::forward<Awaitable>(target);
	co_return;
}
coroutine<void> sleep_coroutine() {
	using namespace std::chrono_literals;
	std::this_thread::sleep_for(0.5s);
	co_return;
}
coroutine<bool> stop_coroutine() {
	if (co_await stamp::task::co_get_request_stop()) {
		co_return true;
	}
	co_return false;
}
coroutine<void> increment_coroutine(std::atomic_int* target) {
	target->fetch_add(1);
	target->notify_all();
	co_return;
}

struct move_t {
	move_t() = default;
	move_t(const move_t&) = delete;
	move_t(move_t&&) = default;
	move_t& operator =(const move_t&) = delete;
	move_t& operator =(move_t&&) = default;
};
coroutine<move_t> move_coroutine() {
	co_return move_t{};
}

struct co_lock_state_t {
	std::atomic_int access_count;
	std::atomic_int max_access_count;
	std::atomic_int shared_access_count;
	std::atomic_int max_shared_access_count;
};
coroutine<void> increment_and_co_lock_coroutine(std::atomic_int* target, co_lock* lock_v, co_lock_state_t* state) {
	using namespace std::chrono_literals;

	std::this_thread::sleep_for(2ms);

	{
		auto l = co_await lock_v->lock();

		int ac = state->access_count.fetch_add(1) + 1;
		int mac = state->max_access_count.load();

		if (ac > mac) {
			state->max_access_count.compare_exchange_strong(mac, ac);
		}

		std::this_thread::sleep_for(3ms);

		state->access_count.fetch_sub(1);
	}
	co_await *thread_pool::current_threadpool();

	target->fetch_add(1);
	target->notify_all();

	co_return;
}
coroutine<void> increment_and_semaphore_coroutine(std::atomic_int* target, co_binary_semaphore* semaphore, co_lock_state_t* state) {
	using namespace std::chrono_literals;

	std::this_thread::sleep_for(2ms);

	{
		co_await semaphore->acquire();

		int ac = state->access_count.fetch_add(1) + 1;
		int mac = state->max_access_count.load();

		if (ac > mac) {
			state->max_access_count.compare_exchange_strong(mac, ac);
		}

		std::this_thread::sleep_for(3ms);

		state->access_count.fetch_sub(1);

		co_await semaphore->release();
	}

	co_await *thread_pool::current_threadpool();

	target->fetch_add(1);
	target->notify_all();

	co_return;
}
coroutine<void> acquire_semaphore_then_return(co_semaphore<>* semaphore) {
	co_await semaphore->acquire();
	co_return;
}
coroutine<bool> try_acquire_semaphore_then_return(co_semaphore<>* semaphore) {
	bool v = co_await semaphore->try_acquire();
	co_return v;
}
coroutine<void> release_semaphore_then_return(co_semaphore<>* semaphore) {
	co_await semaphore->release();
	co_return;
}
coroutine<void> do_mutex(co_mutex* lock) {
	co_await lock->lock();
	co_await lock->unlock();
	co_return;
}
coroutine<void> do_try_mutex(co_mutex* lock) {
	if (co_await lock->try_lock()) {
		co_await lock->unlock();
	}

	co_return;
}

struct mutex_test_state_t {
	std::atomic_int access_count = 0;
	std::atomic_int max_access_count = 0;
	std::atomic_int completed_count = 0;
};

void update_max(std::atomic_int& target, int value) {
	int current = target.load();
	while (current < value && !target.compare_exchange_weak(current, value)) {}
}

coroutine<void> co_mutex_test_coroutine(co_mutex* mutex, mutex_test_state_t* state) {
	using namespace std::chrono_literals;

	co_await mutex->lock();
	int access_count = state->access_count.fetch_add(1) + 1;
	update_max(state->max_access_count, access_count);
	std::this_thread::sleep_for(2ms);
	state->access_count.fetch_sub(1);
	co_await mutex->unlock();

	state->completed_count.fetch_add(1);
	state->completed_count.notify_all();
	co_return;
}

struct shared_mutex_test_state_t {
	std::atomic_int reader_count = 0;
	std::atomic_int max_reader_count = 0;
	std::atomic_int writer_count = 0;
	std::atomic_int max_writer_count = 0;
	std::atomic_int violation_count = 0;
	std::atomic_int completed_count = 0;
};

coroutine<void> co_shared_mutex_reader_coroutine(co_shared_mutex* mutex, shared_mutex_test_state_t* state) {
	using namespace std::chrono_literals;

	co_await mutex->lock_shared();
	int reader_count = state->reader_count.fetch_add(1) + 1;
	update_max(state->max_reader_count, reader_count);
	if (state->writer_count.load() != 0) {
		state->violation_count.fetch_add(1);
	}
	std::this_thread::sleep_for(2ms);
	state->reader_count.fetch_sub(1);
	co_await mutex->unlock_shared();

	state->completed_count.fetch_add(1);
	state->completed_count.notify_all();
	co_return;
}

coroutine<void> co_shared_mutex_writer_coroutine(co_shared_mutex* mutex, shared_mutex_test_state_t* state) {
	using namespace std::chrono_literals;

	co_await mutex->lock();
	int writer_count = state->writer_count.fetch_add(1) + 1;
	update_max(state->max_writer_count, writer_count);
	if (state->reader_count.load() != 0 || writer_count != 1) {
		state->violation_count.fetch_add(1);
	}
	std::this_thread::sleep_for(2ms);
	state->writer_count.fetch_sub(1);
	co_await mutex->unlock();

	state->completed_count.fetch_add(1);
	state->completed_count.notify_all();
	co_return;
}


TEST(Coroutine, Invokation) {
	coroutine<void> noop_coroutine_v = noop_coroutine();
	EXPECT_EQ(static_cast<bool>(noop_coroutine_v), true);
}

TEST(Coroutine, Destruction) {
	coroutine<void> noop_coroutine_v = noop_coroutine();

	EXPECT_EQ(static_cast<bool>(noop_coroutine_v), true);

	noop_coroutine_v.~coroutine();

	EXPECT_EQ(static_cast<bool>(noop_coroutine_v), false);
}

TEST(Coroutine, NullAssign) {
	coroutine<void> null_co = nullptr;

	EXPECT_EQ(static_cast<bool>(null_co), false);
	null_co.~coroutine();
	EXPECT_EQ(static_cast<bool>(null_co), false);
}

TEST(Coroutine, Copy) {
	{
		coroutine<void> noop_coroutine_v = noop_coroutine();
		coroutine<void> copy = noop_coroutine_v;
		EXPECT_EQ(copy == noop_coroutine_v, true);
		EXPECT_EQ(copy.use_count(), 2);

		EXPECT_EQ(noop_coroutine_v.done(), false);
		EXPECT_EQ(copy.done(), false);

		noop_coroutine_v.~coroutine();
		EXPECT_EQ(copy.use_count(), 1);
		copy.resume();

		EXPECT_EQ(copy.done(), true);
	}
	{
		coroutine<void> copy = nullptr;
		coroutine<void> noop_coroutine_v = noop_coroutine();
		copy = noop_coroutine_v;
		EXPECT_EQ(copy == noop_coroutine_v, true);
		EXPECT_EQ(copy.use_count(), 2);

		EXPECT_EQ(noop_coroutine_v.done(), false);
		EXPECT_EQ(copy.done(), false);

		noop_coroutine_v.~coroutine();
		EXPECT_EQ(copy.use_count(), 1);
		copy.resume();

		EXPECT_EQ(copy.done(), true);
	}
}

TEST(Coroutine, Move) {
	{
		coroutine<void> noop_coroutine_v = noop_coroutine();
		coroutine<void> copy = std::move(noop_coroutine_v);
		EXPECT_EQ(static_cast<bool>(noop_coroutine_v), false);
		EXPECT_EQ(copy.use_count(), 1);

		EXPECT_EQ(copy.done(), false);

		noop_coroutine_v.~coroutine();
		EXPECT_EQ(copy.use_count(), 1);
		copy.resume();

		EXPECT_EQ(copy.done(), true);
	}
	{
		coroutine<void> copy = nullptr;
		coroutine<void> noop_coroutine_v = noop_coroutine();
		copy = std::move(noop_coroutine_v);
		EXPECT_EQ(static_cast<bool>(noop_coroutine_v), false);
		EXPECT_EQ(copy.use_count(), 1);

		EXPECT_EQ(copy.done(), false);

		noop_coroutine_v.~coroutine();
		EXPECT_EQ(copy.use_count(), 1);
		copy.resume();

		EXPECT_EQ(copy.done(), true);
	}
}

TEST(Coroutine, Comparison) {
	coroutine<void> coroutine_1 = noop_coroutine();
	coroutine<void> coroutine_2 = noop_coroutine();

	EXPECT_EQ(coroutine_1 == coroutine_1, true);
	EXPECT_EQ(coroutine_1 != coroutine_1, false);

	EXPECT_EQ(coroutine_1 == coroutine_2, false);
	EXPECT_EQ(coroutine_1 != coroutine_2, true);

	EXPECT_EQ(coroutine_1 >= coroutine_1, true);
	EXPECT_EQ(coroutine_1 <= coroutine_1, true);

	EXPECT_EQ(coroutine_1 > coroutine_2, !(coroutine_1 < coroutine_2));
	EXPECT_EQ(coroutine_1 < coroutine_2, !(coroutine_1 > coroutine_2));
	EXPECT_EQ(coroutine_1 <= coroutine_2, !(coroutine_1 > coroutine_2));
	EXPECT_EQ(coroutine_1 >= coroutine_2, !(coroutine_1 < coroutine_2));
}

TEST(Coroutine, Return) {
	coroutine<int> return_coroutine_v = return_coroutine();

	return_coroutine_v.resume();

	EXPECT_EQ(return_coroutine_v.result(), 1);
}

TEST(Coroutine, Casting) {
	coroutine<void> return_coroutine_v = return_coroutine();

	return_coroutine_v.resume();

	EXPECT_EQ(return_coroutine_v.done(), true);
}

// cannot be used due to breakpoint inside of uncaught exception triggers breakpoint
/*TEST(Coroutine, Error) {
	coroutine<void> throw_coroutine_v = throw_coroutine();

	throw_coroutine_v.resume();

	EXPECT_EQ(static_cast<bool>(throw_coroutine_v.exception()), true);
}*/
TEST(Coroutine, Stop) {
	coroutine<bool> stop_coroutine_v = stop_coroutine();

	stop_coroutine_v.stop();
	stop_coroutine_v.resume();

	EXPECT_EQ(stop_coroutine_v.result(), true);
}
TEST(Coroutine, MoveOnly) {
	coroutine<move_t> move_coroutine_v = move_coroutine();
	move_coroutine_v.resume();

	auto result = std::move(move_coroutine_v.result());
	// result is now invalid
}


TEST(Coroutine, CoAwaitChain) {
	coroutine<void> noop_coroutine_v = noop_coroutine();

	coroutine<void> co_await_coroutine_v = co_await_coroutine(noop_coroutine_v); 
	coroutine<void> h = co_await_coroutine(co_await_coroutine_v);
	h.resume();// executes noop: implicit co_await resume

	EXPECT_EQ(h.done(), true);
}


TEST(Coroutine, TaskQueue) {
	constexpr int target_count = 100;

	task_queue queue{};

	std::atomic_int value = 0;

	for (int i = 0; i < target_count; i++) {
		queue.emplace(increment_coroutine, &value);
	}

	int dequeue_count = 0;

	while (dequeue_count < target_count) {
		auto bulk = queue.wait_dequeue_bulk();
		for (auto& v : bulk) {
			if (!v) continue;
			v.resume();
			dequeue_count++;
		}
	}

	EXPECT_EQ(value, target_count);
}


TEST(Coroutine, TimerTaskQueueEnqueue) {
	using namespace std::chrono_literals;

	auto delay = 200ms;
	auto delay_padded = 190ms;

	timer_task_queue queue{};
	
	auto now_v = timer_task_queue::clock::now();

	auto noop_v = queue.emplace_until(timer_task_queue::clock::now() + delay, noop_coroutine);
	auto next_v = queue.pop_wait();

	auto then_v = timer_task_queue::clock::now();

	EXPECT_EQ(noop_v, next_v);
	EXPECT_GE(then_v, now_v + delay_padded);
}

TEST(Coroutine, ThreadPoolEnqueue) {
	constexpr int target_count = 100;

	thread_pool pool{4};
	
	std::atomic_int value = 0;

	for (int i = 0; i < target_count; i++) {
		pool.queue().emplace(increment_coroutine, &value);
	}

	int t;
	while ((t = value.load()) < target_count) {
		value.wait(t);
	}

	pool.kill();
}


TEST(Coroutine, CoLock) {
	constexpr int target_count = 100;

	thread_pool pool{8};

	std::atomic_int value = 0;
	co_lock lock_v{};
	co_lock_state_t state{};

	for (int i = 0; i < target_count; i++) {
		pool.queue().emplace(increment_and_co_lock_coroutine, &value, &lock_v, &state);
	}

	int t;
	while ((t = value.load()) < target_count) {
		value.wait(t);
	}

	EXPECT_EQ(state.access_count.load(), 0);
	EXPECT_EQ(state.max_access_count.load(), 1);

	pool.kill();
}

TEST(Coroutine, BlockSemaphore) {
	co_semaphore<> semaphore_v{0};
	coroutine<void> coroutine_v = acquire_semaphore_then_return(&semaphore_v);

	coroutine_v.resume();

	EXPECT_EQ(coroutine_v.done(), false);
}
TEST(Coroutine, NonBlockedSemaphore) {
	co_semaphore<> semaphore_v{1};
	coroutine<void> coroutine1_v = acquire_semaphore_then_return(&semaphore_v);
	coroutine<void> coroutine2_v = acquire_semaphore_then_return(&semaphore_v);

	coroutine1_v.resume();
	coroutine2_v.resume();

	EXPECT_EQ(coroutine1_v.done(), true);
	EXPECT_EQ(coroutine2_v.done(), false);
}
TEST(Coroutine, MultiSemaphore) {
	co_semaphore<> semaphore_v{2};
	coroutine<void> coroutine1_v = acquire_semaphore_then_return(&semaphore_v);
	coroutine<void> coroutine2_v = acquire_semaphore_then_return(&semaphore_v);
	coroutine<void> coroutine3_v = acquire_semaphore_then_return(&semaphore_v);

	coroutine1_v.resume();
	coroutine2_v.resume();
	coroutine3_v.resume();

	EXPECT_EQ(coroutine1_v.done(), true);
	EXPECT_EQ(coroutine2_v.done(), true);
	EXPECT_EQ(coroutine3_v.done(), false);
}
TEST(Coroutine, ReleaseSemaphore) {
	co_semaphore<> semaphore_v{0};
	coroutine<void> coroutine1_v = release_semaphore_then_return(&semaphore_v);
	coroutine<void> coroutine2_v = acquire_semaphore_then_return(&semaphore_v);

	coroutine1_v.resume();
	coroutine2_v.resume();

	EXPECT_EQ(coroutine1_v.done(), true);
	EXPECT_EQ(coroutine2_v.done(), true);
}
TEST(Coroutine, TryAcquireSemaphore) {
	co_semaphore<> semaphore_v{1};
	coroutine<bool> coroutine1_v = try_acquire_semaphore_then_return(&semaphore_v);
	coroutine<bool> coroutine2_v = try_acquire_semaphore_then_return(&semaphore_v);

	coroutine1_v.resume();
	coroutine2_v.resume();

	EXPECT_EQ(coroutine1_v.done(), true);
	EXPECT_EQ(coroutine2_v.done(), true);
	EXPECT_EQ(coroutine1_v.result(), true);
	EXPECT_EQ(coroutine2_v.result(), false);
}

TEST(Coroutine, Semaphore) {
	constexpr int target_count = 100;

	thread_pool pool{8};

	std::atomic_int value = 0;
	co_binary_semaphore mutex{1};
	co_lock_state_t state{};

	for (int i = 0; i < target_count; i++) {
		pool.queue().emplace(increment_and_semaphore_coroutine, &value, &mutex, &state);
	}

	int t;
	while ((t = value.load()) < target_count) {
		value.wait(t);
	}

	EXPECT_EQ(state.access_count.load(), 0);
	EXPECT_EQ(state.max_access_count.load(), 1);

	pool.kill();
}

TEST(Coroutine, Mutex) {
	co_mutex mutex{};
	coroutine<void> coroutine1_v = do_mutex(&mutex);
	coroutine<void> coroutine2_v = do_mutex(&mutex);

	coroutine1_v.resume();
	coroutine2_v.resume();

	EXPECT_EQ(coroutine1_v.done(), true);
	EXPECT_EQ(coroutine2_v.done(), true);
}

TEST(Coroutine, MutexThreadPool) {
	constexpr int target_count = 100;

	thread_pool pool{8};

	co_mutex mutex{};
	mutex_test_state_t state{};

	for (int i = 0; i < target_count; i++) {
		pool.queue().emplace(co_mutex_test_coroutine, &mutex, &state);
	}

	int completed_count;
	while ((completed_count = state.completed_count.load()) < target_count) {
		state.completed_count.wait(completed_count);
	}

	EXPECT_EQ(state.access_count.load(), 0);
	EXPECT_EQ(state.max_access_count.load(), 1);

	pool.kill();
}

TEST(Coroutine, SharedMutexReaders) {
	constexpr int target_count = 100;

	thread_pool pool{8};

	co_shared_mutex mutex{};
	shared_mutex_test_state_t state{};

	for (int i = 0; i < target_count; i++) {
		pool.queue().emplace(co_shared_mutex_reader_coroutine, &mutex, &state);
	}

	int completed_count;
	while ((completed_count = state.completed_count.load()) < target_count) {
		state.completed_count.wait(completed_count);
	}

	EXPECT_EQ(state.reader_count.load(), 0);
	EXPECT_GT(state.max_reader_count.load(), 1);
	EXPECT_EQ(state.violation_count.load(), 0);

	pool.kill();
}

TEST(Coroutine, SharedMutexReadersAndWriters) {
	constexpr int target_count = 100;

	thread_pool pool{8};

	co_shared_mutex mutex{};
	shared_mutex_test_state_t state{};

	for (int i = 0; i < target_count; i++) {
		if (i % 16 == 15) {
			pool.queue().emplace(co_shared_mutex_writer_coroutine, &mutex, &state);
		}
		else {
			pool.queue().emplace(co_shared_mutex_reader_coroutine, &mutex, &state);
		}
	}

	int completed_count;
	while ((completed_count = state.completed_count.load()) < target_count) {
		state.completed_count.wait(completed_count);
	}

	EXPECT_EQ(state.reader_count.load(), 0);
	EXPECT_EQ(state.writer_count.load(), 0);
	EXPECT_EQ(state.max_writer_count.load(), 1);
	EXPECT_GT(state.max_reader_count.load(), 1);
	EXPECT_EQ(state.violation_count.load(), 0);

	pool.kill();
}
