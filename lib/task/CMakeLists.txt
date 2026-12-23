include(FetchContent)

#source files
set(STAMP_TASK_SOURCES
 "include/stamp/task/semaphore.h")
set(STAMP_TASK_HEADERS
	"include/stamp/task/coroutine.h"
	"include/stamp/task/task_queue.h"
	"include/stamp/task/thread_pool.h"
	"include/stamp/task/queue.h" 
	"include/stamp/task/atomic_lock_guard.h"
	"include/stamp/task/concepts.h"
	"include/stamp/task/task.h"
	"include/stamp/task/stream.h"
	"include/stamp/task/stringstream.h"
	"include/stamp/task/lock.h"
	"include/stamp/task/stdstream.h"
	"include/stamp/task/mutex.h"
)

# add the library
add_library(stamp_task INTERFACE ${STAMP_TASK_SOURCES} ${STAMP_TASK_HEADERS})
add_library(stamp::task ALIAS stamp_task)
target_link_libraries(stamp_task INTERFACE stamp::reflect stamp::core)
target_compile_features(stamp_task INTERFACE cxx_std_20)


# adds a directory to search when finding header files
target_include_directories(stamp_task 
	INTERFACE "include" 
)

include(concurrentqueue)
target_link_libraries(stamp_task INTERFACE concurrentqueue)