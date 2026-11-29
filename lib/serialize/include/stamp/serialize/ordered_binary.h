// stamp/serialize/ordered_binary.h
#ifndef STAMP_SERIALIZE_ORDERED_BINARY_H
#define STAMP_SERIALIZE_ORDERED_BINARY_H

#include <stamp/serialize/serialize_helpers.h>
#include <stamp/serialize/concepts.h>

#include <stamp/reflect/reflect.h>

#include <iostream>
#include <type_traits>
#include <cstdint>
#include <cstring>
#include <bit>
#include <unordered_map>
#include <cstdint>
#include <memory_resource>
#include <stamp/task/coroutine.h>
#include <stamp/task/stream.h>

/*

list of serialization targets:
- strings
- numerics
- c structs
- c pointers ?
- smart pointers
- iterators
- tuple ?
- user defined serialization

todo:
- pointer tracker
- generic serializer. use stamp::task::stream

*/


namespace stamp::serialize {
	class ordered_binary {
	public:

	};

	template<typename T, typename S>
	stamp::task::coroutine<void> ordered_binary_serialize(ordered_binary&, T&& target, S&& stream);
	template<typename T, typename S>
	stamp::task::coroutine<void> ordered_binary_deserialize(ordered_binary&, T&& target, S&& stream);
}

#endif // STAMP_SERIALIZE_ORDERED_BINARY_H
