// stamp/task/stdstream.h
#ifndef STAMP_TASK_STDSTREAM_H
#define STAMP_TASK_STDSTREAM_H

#include <stamp/task/stream.h>
#include <iostream>
#include <string>

namespace stamp::task {
	class co_std_stream_strand;

	class co_std_stream {
		friend class co_std_stream_strand;
		std::iostream* stream;
	public:
		co_std_stream() {}
		co_std_stream(std::iostream& ref) {
			stream = &ref;
		}

		co_std_stream(const co_std_stream&) = delete;
		co_std_stream(co_std_stream&&) = delete;
		co_std_stream& operator =(const co_std_stream&) = delete;
		co_std_stream& operator =(co_std_stream&&) = delete;

		co_std_stream_strand co_iostream_strand();
	};
	class co_std_stream_strand : public co_stream_strand {
		co_std_stream* self;
	public:
		co_std_stream_strand(co_std_stream* self) : self(self) {}
		virtual ~co_std_stream_strand() {}
	protected:
		virtual bool do_eof() const {
			return self->stream->eof();
		}
		virtual bool do_fail() const {
			return self->stream->fail();
		}
		virtual bool do_bad() const {
			return self->stream->bad();
		}
		virtual bool do_good() const {
			return self->stream->good();
		}
		virtual void do_clear() {
			self->stream->clear();
		}

		virtual std::size_t do_get_ppos() const {
			return self->stream->tellp();
		}
		virtual void do_set_ppos(std::size_t pos, co_stream_strand::seekdir dir) {
			switch (dir) {
			case co_stream_strand::beg:
				return self->stream->seekp(pos, std::ios::beg);
			case co_stream_strand::cur:
				return self->stream->seekp(pos, std::ios::cur);
			case co_stream_strand::end:
				return self->stream->seekp(pos, std::ios::end);
			}
		}
		virtual std::size_t do_get_gpos() const {
			return self->stream->tellg();
		}
		virtual void do_set_gpos(std::size_t pos, co_stream_strand::seekdir dir) {
			switch (dir) {
			case co_stream_strand::beg:
				return self->stream->seekg(pos, std::ios::beg);
			case co_stream_strand::cur:
				return self->stream->seekg(pos, std::ios::cur);
			case co_stream_strand::end:
				return self->stream->seekg(pos, std::ios::end);
			}
		}

		virtual std::size_t do_try_put_span(const char* span, std::size_t size) {
			self->stream->write(span, size);
			return size;
		}
		virtual std::size_t do_try_get_span(char* span, std::size_t size) {
			self->stream->read(span, size);
			return size;
		}

		virtual bool do_await_ready() {
			return true;
		}
		virtual bool do_await_suspend(std::coroutine_handle<> h) {
			// never enters
			return true;
		}
		virtual bool do_await_resume() {
			return self->stream->good();
		}
	};

	inline co_std_stream_strand co_std_stream::co_iostream_strand() {
		return co_std_stream_strand(this);
	}
}

#endif // STAMP_TASK_STDSTREAM_H