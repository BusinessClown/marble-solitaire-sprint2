cmake_minimum_required(VERSION 3.16)

project(MarbleSolitaire VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)

# The game rules, the solver and the tic-tac-toe computer player depend only on
# the standard library, so they live in their own library. The app links it,
# and so do the unit tests, which keeps Qt out of the test build.
add_library(game_rules STATIC
  src/marble_game.cpp
  src/marble_game.h
  src/marble_solver.cpp
  src/marble_solver.h
  src/tic_tac_toe_ai.cpp
  src/tic_tac_toe_ai.h
  src/tic_tac_toe_game.cc
  src/tic_tac_toe_game.h
  src/checkers_ai.h src/checkers_ai.cpp
  src/checkers_game.h src/checkers_game.cpp
  src/chess_ai.h src/chess_ai.cpp
  src/chess_game.h src/chess_game.cpp
  src/marble_randomizer.h src/marble_randomizer.cpp
  src/marble_recording.h src/marble_recording.cpp


)
target_include_directories(game_rules PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_executable(marble_solitaire
  src/main.cc
  src/main_window.cc
  src/main_window.h
  src/marble_board_widget.cpp
  src/marble_board_widget.h
  src/tic_tac_toe_widget.cc
  src/tic_tac_toe_widget.h
  assets/assets.qrc
  src/checkers_widget.h src/checkers_widget.cpp
  src/chess_board_widget.h src/chess_board_widget.cpp
  src/checkable_combo_box.h src/checkable_combo_box.cpp
)
target_link_libraries(marble_solitaire PRIVATE
  game_rules
  Qt${QT_VERSION_MAJOR}::Widgets
)
set_target_properties(marble_solitaire PROPERTIES
  WIN32_EXECUTABLE ON
  MACOSX_BUNDLE ON
)

if(MSVC)
  set(MARBLE_WARNING_FLAGS /W4)
else()
  set(MARBLE_WARNING_FLAGS -Wall -Wextra)
endif()
target_compile_options(game_rules PRIVATE ${MARBLE_WARNING_FLAGS})
target_compile_options(marble_solitaire PRIVATE ${MARBLE_WARNING_FLAGS})

# include(CTest) defines the BUILD_TESTING option (ON by default) and calls
# enable_testing().
include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()