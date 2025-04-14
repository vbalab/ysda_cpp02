find_path(GLOG_INCLUDE_DIR glog/logging.h)
find_library(GLOG_LIBRARY NAMES glog)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(glog DEFAULT_MSG GLOG_LIBRARY GLOG_INCLUDE_DIR)

if(GLOG_LIBRARY AND GLOG_INCLUDE_DIR)
  set(glog_FOUND TRUE)
  set(GLOG_LIBRARIES ${GLOG_LIBRARY})
  set(GLOG_INCLUDE_DIRS ${GLOG_INCLUDE_DIR})
endif()
