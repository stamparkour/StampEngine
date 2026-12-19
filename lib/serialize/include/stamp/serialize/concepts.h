// stamp/serialize/concepts.h
#ifndef STAMP_SERIALIZE_CONCEPTS_H
#define STAMP_SERIALIZE_CONCEPTS_H

#include <concepts>
#include <coroutine>

namespace stamp::serialize {
	

	template<typename T>
	concept json_key_c = std::convertible_to<std::string, T>;

	template<typename Container>
	concept array_iterable_c =
		requires {
			typename Container::iterator;
			typename Container::value_type;
		} &&
		std::forward_iterator<typename Container::iterator>&&
		requires (Container c, typename Container::iterator i, typename Container::value_type v) {
			{ std::begin(c) } -> std::same_as<typename Container::iterator>;
			{ std::end(c) } -> std::same_as<typename Container::iterator>;
			{ *i } -> std::same_as<typename Container::value_type&>;
			{ *i = v } -> std::same_as<typename Container::value_type&>;
		};
	template<typename Container>
	concept array_json_pair_iterable_c =
		array_iterable_c<Container> &&
		requires {
		typename Container::value_type::first_type;
		typename Container::value_type::second_type;
	}&&
		json_key_c<typename Container::value_type::first_type>;


	template<typename Container>
	concept inserter_iterable_c =
		array_iterable_c<Container> &&
		requires (Container c, typename Container::iterator i, typename Container::value_type v) {
			c.insert(i, v);
			{ std::inserter(c, i) } -> std::same_as<std::insert_iterator<Container>>;
		};

	template<typename Container>
	concept inserter_json_pair_iterable_c =
		inserter_iterable_c<Container> &&
		requires {
			typename Container::value_type::first_type;
			typename Container::value_type::second_type;
		}&&
		json_key_c<typename Container::value_type::first_type>;

	
};

#endif // STAMP_SERIALIZE_CONCEPTS_H