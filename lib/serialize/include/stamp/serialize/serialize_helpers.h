// stamp/serialize/serialize_helpers.h
#ifndef STAMP_SERIALIZE_SERIALIZE_HELPERS_H
#define STAMP_SERIALIZE_SERIALIZE_HELPERS_H

#include <stdexcept>

namespace stamp::serialize {
	class serialize_error : public std::runtime_error {
	public:
		using std::runtime_error::runtime_error;
	};
}

#endif // STAMP_SERIALIZE_SERIALIZE_HELPERS_H
