// stamp/task/stream.h
#ifndef STAMP_TASK_STREAM_H
#define STAMP_TASK_STREAM_H

#include <coroutine>
#include <cstdlib>
#include <concepts>
#include <stamp/task/coroutine.h>

namespace stamp::task {
	// 
	/**
	* @brief interface for coroutine stream.
	* each strand is assumed to have one owner that is running at a time (no syncing)
	* assumes a co_await before destruction.
	* 
	* example:
	* ``` cpp
	* co_stream_strand* strand;
	* strand.set_ppos(0, co_stream_strand::beg);
	* strand.put_span("Hello", 5);
	* co_await strand; // syncs every action beforehand.
	* ```
	*/
	class co_stream_strand {
	public:
		enum seekdir : std::size_t {
			cur,
			beg,
			end
		};
		enum state : std::size_t {
			goodbit = 0,
			eofbit = 1, // end of file
			failbit = 2, // operation failed
			badbit = 4, // irrecoverable stream error
		};
	private:
		state status_v = goodbit;
	protected:
		std::size_t ppos_v, gpos_v = 0;

		virtual void do_set_ppos(std::size_t pos, seekdir) = 0;
		virtual void do_set_gpos(std::size_t pos, seekdir) = 0;

		virtual std::size_t do_try_put_span(const char* span, std::size_t size) = 0;
		virtual std::size_t do_try_get_span(char* span, std::size_t size) = 0;
		virtual std::size_t do_try_peek_span(char* span, std::size_t size) = 0;

		virtual bool do_await_ready() = 0;
		virtual bool do_await_suspend(std::coroutine_handle<> h) = 0;
		virtual bool do_await_resume() = 0;
	public:
		co_stream_strand() = default;
		co_stream_strand(const co_stream_strand&) = delete;
		co_stream_strand(co_stream_strand&&) = default;
		co_stream_strand& operator =(const co_stream_strand&) = delete;
		co_stream_strand& operator =(co_stream_strand&&) = default;

		virtual ~co_stream_strand() = default;

		// flushes strand
		// returns equivalend to `good()`
		auto operator co_await() {
			struct await_t {
				co_stream_strand* self;
				bool await_ready() { return self->do_await_ready(); }
				bool await_suspend(std::coroutine_handle<> h) { return self->do_await_suspend(h); }
				bool await_resume() { return self->do_await_resume(); }
			};
			return await_t{this};
		}

		bool eof() const { return status_v & eofbit; }
		bool fail() const { return status_v & (failbit | badbit); }
		bool bad() const { return status_v & badbit; }
		bool good() const { return !status_v; }
		void clear(state new_status = goodbit) { status_v = new_status; }
		state rdstate() const { return status_v; }
		void setstate(state new_status) { clear(state{new_status | status_v}); }

		explicit operator bool() const { return !fail(); }
		bool operator !() const { return !(bool)*this; }

		std::size_t get_ppos() const { return ppos_v; }
		void set_ppos(std::size_t pos, seekdir d) { do_set_ppos(pos, d); }
		std::size_t get_gpos() const { return gpos_v; }
		void set_gpos(std::size_t pos, seekdir d) { do_set_gpos(pos, d); }

		// returns amount of characters wrote
		std::size_t try_put_span(const char* span, std::size_t size) { return do_try_put_span(span, size); }
		// returns amount of characters read
		std::size_t try_get_span(char* span, std::size_t size) { return do_try_get_span(span, size); }
		// returns number of characters read. does not updates gpos. if returned 0, then buffer needs to be synced; else, buffer does not need to be synced
		std::size_t try_peek_span(char* span, std::size_t size) { return do_try_peek_span(span, size); }

		// puts full span
		// bool total_write_count = co_await put_span(...);
		// call good() to determine if successful
		// guarantees at least one call to co_await *this (sync this strand)
		coroutine<std::size_t> put_span(const char* span, std::size_t size, bool force_sync = true) {
			std::size_t total_write = 0;
			while (size > 0) {
				std::size_t p = try_put_span(span, size);
				size -= p;
				span += p;
				total_write += p;
				if (!force_sync && size == 0) co_return total_write;
				if (!(co_await *this)) co_return total_write;
			}
			co_return total_write;
		}
		// gets full span
		// std::size_t total_read_count = co_await get_span(...);
		// call good() to determine if successful
		coroutine<std::size_t> get_span(char* span, std::size_t size) {
			std::size_t total_read = 0;
			while (size > 0) {
				std::size_t p = try_get_span(span, size);
				size -= p;
				span += p;
				total_read += p;
				if (size == 0) break;
				if (!(co_await *this)) co_return total_read;
			}
			co_return total_read;
		}
		// peeks span. guarantees one character peeked or if 0, then !good(). does not update gpos.
		// std::size_t total_read_count = co_await get_span(...);
		// call good() to determine if successful
		coroutine<std::size_t> peek_span(char* span, std::size_t size) {
			std::size_t total_read = try_peek_span(span, size);
			if (total_read == 0) {
				if (!(co_await *this)) co_return 0;
				total_read = try_peek_span(span, size);
			}
			co_return total_read;
		}
	};

	//template<typename T>
	//class co_stream_iterator {
	//public:
	//	using value_type = T;
	//	co_stream_iterator(co_stream_strand& target) {
	//		target.set_gpos(0);
	//		target.set_ppos(0);
	//	}

	//	std::size_t size() {

	//	}
	//	bool is_end() const {

	//	}

	//	coroutine<T> get() {

	//	}
	//	coroutine<void> set(const T& val) {

	//	}
	//};

	template<typename T>
	concept is_co_istream =
		requires (T a) {
			{ a.co_istream_strand() } -> std::derived_from<co_stream_strand>;
		};
	template<typename T>
	concept is_co_ostream =
		requires (const T a) {
			{ a.co_ostream_strand() } -> std::derived_from<co_stream_strand>;
		};
	template<typename T>
	concept is_co_iostream =
		is_co_istream<T> ||
		is_co_ostream<T> ||
		requires (T a) {
			{ a.co_iostream_strand() } -> std::derived_from<co_stream_strand>;
		};
}

#endif // STAMP_TASK_STREAM_H