// stamp/reflect/std/reflect_tuple.h
#pragma once
#ifndef STAMP_REFLECT_STD_REFLECT_TUPLE_H
#define STAMP_REFLECT_STD_REFLECT_TUPLE_H

#include <stamp/reflect/reflect_traits.h>
#include <stamp/reflect/reflect_types.h>
#include <tuple>

namespace stamp::reflect::desc {
	template<typename... Arg>
	struct reflect_traits<std::tuple<Arg...>> {
		using type = std::tuple<Arg...>;
		static constexpr string_literal space = "std::";
		static constexpr string_literal name = concat_cstring_v<"tuple<", comma_list_string_literals_v<traits::name_v<Arg>...>, ">">;
		static constexpr string_literal basic_name = "tuple";
		static constexpr string_literal full_name = concat_cstring_v<"std::tuple<", comma_list_string_literals_v<traits::full_name_v<Arg>...>, ">">;
		 
		//static constexpr auto functions = []<std::size_t... Is>(std::index_sequence<Is...>) -> auto {
		//	return std::tuple{
		//		reflect(tag::named_tag_t<integral_to_string_literal_v<std::size_t, Is>>{},+[](const type* self) -> decltype(std::get<Is>(*self)) { return std::get<Is>(*self); }/*, tag::ref_function_attrib_t{} */)...,
		//		reflect(tag::named_tag_t<integral_to_string_literal_v<std::size_t, Is>>{},+[](type* self) -> decltype(std::get<Is>(*self)) { return std::get<Is>(*self); }/*, tag::ref_function_attrib_t{} */)...
		//	};
		//}(std::make_index_sequence<std::tuple_size_v<type>>{});
		
		static constexpr auto constructors = std::tuple{
			reflect_constructor<type, Arg...>()
		};
	};

}

#endif // STAMP_REFLECT_STD_REFLECT_TUPLE_H