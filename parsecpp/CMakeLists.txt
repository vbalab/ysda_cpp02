file(GLOB_RECURSE SOLUTION_SRC CONFIGURE_DEPENDS "lib/*.cpp")

add_shad_library(parsecpp-lib ${SOLUTION_SRC})
target_include_directories(parsecpp-lib PRIVATE ../parsecpp-constants)

function(add_target NAME FILE)
  add_catch(${NAME} ${FILE})

  target_include_directories(${NAME} PRIVATE ../parsecpp-constants)
  target_include_directories(${NAME} PRIVATE lib)
  target_link_libraries(${NAME} PRIVATE parsecpp-lib)
endfunction()


add_target(test_parsecpp tests/test_parsecpp.cpp)
