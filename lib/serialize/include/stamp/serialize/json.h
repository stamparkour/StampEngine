// stamp/serialize/json.h
#ifndef STAMP_SERIALIZE_JSON_H
#define STAMP_SERIALIZE_JSON_H

#include <stamp/reflect/reflect.h>
#include <stamp/reflect/string_literal.h>
#include <stamp/task/coroutine.h>  
#include <stamp/task/stream.h>  
#include <stamp/serialize/concepts.h>  
#include <stamp/serialize/serialize_helpers.h>  
#include <string>
#include <string_view>
#include <unordered_map>
#include <functional>
#include <iterator>
#include <charconv>
#include <regex>
#include <optional>

// implemented:
// - json_in
//   - numerics
//	 - std::string?
//	 - bool
// - json_out
//   - numerics
//	 - std::string?

namespace stamp::serialize {

	namespace detail {
		inline bool is_whitespace_ascii(char c) {
			switch (c) {
			case ' ':
			case '\r':
			case '\n':
			case '\t':
				return true;
			default:
				return false;
			}
		}
		inline bool is_json_delim_ascii(char c) {
			switch (c) {
			case ',':
			case '}':
			case '{':
			case '[':
			case ']':
				return true;
			default:
				return false;
			}
		}

		template<typename IS>
		inline void skip_whitespace(IS& is) {
			char next_char;
			while (true) {
				next_char = (char)is.peek();
				if (!is) return; // should throw something
				if (!is_whitespace_ascii(next_char)) {
					break;
				}
				is.get();
			}
		}

		template<typename OS>
		inline void print_newline(OS& os, const char* format) {
			if (format == nullptr) return;
			if (format->newline_str[0] != '\0')
				os.write(format->newline_str, std::strlen(format));
		}
		template<typename OS>
		inline void print_spacing(OS& os, const char* format) {
			if (format == nullptr) return;
			if (format->spacing_str[0] != '\0')
				os.write(format->spacing_str, std::strlen(format));
		}
		template<typename OS>
		inline void print_nested(OS& os, const char* format, std::size_t call_depth) {
			if (format == nullptr) return;
			if (format->nested_str[0] != '\0')
				for (std::size_t i = call_depth; i; --i)
					os.write(format->nested_str, std::strlen(format));
		}

		template<typename IS>
		inline char32_t parse_hex4(IS& is) {
			char buf[4];
			is.read(buf, sizeof(buf));
			std::uint32_t out;
			std::from_chars(std::begin(buf), std::end(buf), out, 16);
			return out;
		}

		template<typename IS>
		inline char escape_to_char(IS& is) {
			char c = (char)is.peek();
			if (!is) return 0; // should throw something
			is.get();

			switch (c) {
			case '0':
				return '\0';
			case 'n':
				return '\n';
			case 'r':
				return '\r';
			case 't':
				return '\t';
			case 'b':
				return '\b';
			case 'f':
				return '\f';
			case 'u': 
				return (char)parse_hex4(is); // should be fixed to support unicode 32
			default:
				return c;
			}
		}

		template<typename T> requires (std::is_integral_v<T> || std::is_floating_point_v<T>)
			stamp::task::coroutine<void> json_serialize_impl(stamp::task::co_stream_strand& strand, const T& val) {
			std::array<char, 64> str;
			std::to_chars_result r = std::to_chars(str.begin(), str.end(), val);
			if (r.ec != std::errc{}) throw serialize_error(std::string{} + "to_chars error: " + std::to_string((long)r.ec));
			std::size_t length = r.ptr() - str.begin();

			char* start = str.data();
			co_await strand.put_span(str, length, false);
		}

		stamp::task::coroutine<void> json_serialize_impl(stamp::task::co_stream_strand& strand, const std::string& val) {
			co_await strand.put_span("\"", 1, false);
			co_await strand.put_span(val.c_str(), val.size(), false); // TODO: do escape characters
			co_await strand.put_span("\"", 1, false);
		}
		stamp::task::coroutine<void> json_serialize_impl(stamp::task::co_stream_strand& strand, bool val) {
			if (val) {
				co_await strand.put_span("true", 4, false);
			}
			else {
				co_await strand.put_span("false", 5, false);
			}
		}
		template<typename T>
		stamp::task::coroutine<void> json_serialize_impl(stamp::task::co_stream_strand& strand, const std::optional<T>& val) {
			if (val) {
				co_await json_serialize_impl(strand, val.value());
			}
			else {
				co_await strand.put_span("null", 5, false);
			}
		}
		template<typename T> requires std::is_integral_v<T>
			stamp::task::coroutine<void> json_deserialize_impl(stamp::task::co_stream_strand& strand, T& val) {
			static std::regex number_regex{"^[-+]?\\d+$"};
			static std::regex partial_number_regex{"^[-+]?\\d*$"};
			std::array<char, 64> str;
			char* c = str.data();
			while (true) {
				// peek one and inc c
				co_await strand.peek_span(c++, 1);
				// if c is now end. throw
				if (c == std::to_address(str.end())) throw serialize_error("buffer overflow");
				// if strand not good, throw
				if (!strand.good()) throw serialize_error("strand not good.");
				// make null terminated
				*c = 0;

				// if is number, move forward one character.
				if (std::regex_match(str.data(), partial_number_regex)) {
					co_await strand.get_span(nullptr, 1);
				}
				// else, undo last char and break
				else {
					--c;
					*c = 0;
					break;
				}
			}
			// c should point to the null terminated char
			std::size_t len = c - str.data();
			if (len == 0) {
				throw serialize_error("failed to parse number. no characters matched");
			}
			if (!std::regex_match(str.data(), number_regex)) {
				throw serialize_error("failed to parse number. token is invalid");
			}
			// str is guaranteed to be an integer

			// TODO: add custom int parser
			std::to_chars_result r = std::from_chars(str.begin(), str.end(), val);
		}
		template<typename T> requires std::is_floating_point_v<T>
		stamp::task::coroutine<void> json_deserialize_impl(stamp::task::co_stream_strand& strand, T& val) {
			static std::regex number_regex{"[-+]?\\d+(\\.\\d+)?([eE][-+]?\\d+)?"};
			static std::regex partial_number_regex{"[-+\\d]?\\d*(\\.\\d*)?([eE][-+]?\\d*)?"};
			std::array<char, 64> str;
			char* c = str.data();
			while (true) {
				// peek one and inc c
				co_await strand.peek_span(c++, 1);
				// if c is now end. throw
				if (c == std::to_address(str.end())) throw serialize_error("buffer overflow");
				// if strand not good, throw
				if (!strand.good()) throw serialize_error("strand not good.");
				// make null terminated
				*c = 0;

				// if is number, move forward one character.
				if (std::regex_match(str.data(), partial_number_regex)) {
					co_await strand.get_span(nullptr, 1);
				}
				// else, undo last char and break
				else {
					--c;
					*c = 0;
					break;
				}
			}
			// c should point to the null terminated char
			std::size_t len = c - str.data();
			if (len == 0) {
				throw serialize_error("failed to parse string. no characters matched");
			}
			if (!std::regex_match(str.data(), number_regex)) {
				throw serialize_error("failed to parse string. token is invalid");
			}
			// str is guaranteed to be a json number

			// TODO: add custom int parser
			std::to_chars_result r = std::from_chars(str.begin(), str.end(), val);
		}

		stamp::task::coroutine<void> json_deserialize_impl(stamp::task::co_stream_strand& strand, ::std::string& val) {
			static std::regex regex{"^\"(\\\\.|[^\\\\\\r\\n\"])*\"$"};
			static std::regex partial_regex{"^\"(\\\\.|[^\\\\\\r\\n\"])*\\\\?\"?$"};
			std::array<char, 64> str;
			char* c = str.data();
			while (true) {
				// peek one and inc c
				co_await strand.peek_span(c++, 1);
				// if c is now end. throw
				if (c == std::to_address(str.end())) throw serialize_error("buffer overflow");
				// if strand not good, throw
				if (!strand.good()) throw serialize_error("strand not good.");
				// make null terminated
				*c = 0;

				// if is number, move forward one character.
				if (std::regex_match(str.data(), partial_regex)) {
					co_await strand.get_span(nullptr, 1);
				}
				// else, undo last char and break
				else {
					--c;
					*c = 0;
					break;
				}
			}
			// c should point to the null terminated char
			std::size_t len = c - str.data();
			if (len == 0) {
				throw serialize_error("failed to parse number. no characters matched");
			}
			if (!std::regex_match(str.data(), regex)) {
				throw serialize_error("failed to parse number. token is invalid");
			}
			// str is guaranteed to be a json string

			// TODO: add custom string parser
		}
	}

	class json {
	public:
		json() {
			
		}
		template<typename T>
		stamp::task::coroutine<void> serialize(stamp::task::co_stream_strand& strand, T&& target) {
			co_await detail::json_serialize_impl(strand, std::forward<T>(target));
		}
		template<typename T>
		stamp::task::coroutine<void> deserialize(stamp::task::co_stream_strand& strand, T&& target) {
			co_await detail::json_deserialize_impl(strand, std::forward<T>(target));
		}
	};
}

#endif // STAMP_SERIALIZE_JSON_H