# depends on boost system

message("importing boost asio...")

FetchContent_Declare(
	boost_asio 
	GIT_REPOSITORY https://github.com/boostorg/asio.git
	GIT_TAG boost-1.93.0
	DOWNLOAD_EXTRACT_TIMESTAMP ON
	FIND_PACKAGE_ARGS
)

set(BUILD_SHARED_LIBS OFF)
FetchContent_MakeAvailable(boost_asio)

if(boost_asio_POPULATED)
	message("boost asio found!")
else()
	message("failed to find boost asio")
endif()
