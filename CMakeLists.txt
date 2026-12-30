cmake_minimum_required(VERSION 3.16)
project(avenging_oz_gravity CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
	raylib
	GIT_REPOSITORY https://github.com/raysan5/raylib.git
	GIT_TAG 5.5
	GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(raylib)

add_library(game_core STATIC
		src/game/model/card.cpp
		src/game/model/combatant.cpp
		src/game/model/deck.cpp
		src/game/rules/rules.cpp
		src/game/rules/targeting.cpp
		src/game/rules/effects.cpp
		src/game/rules/play.cpp
		src/game/rules/turn.cpp
		src/game/view/text.cpp
		src/game/loader/csv.cpp
		src/game/loader/effect_parser.cpp
		src/game/loader/row_reader.cpp
		src/game/loader/effect_list.cpp
		src/game/loader/card_loader.cpp
        src/game/loader/enemy_loader.cpp
		src/game/model/game_data.cpp
		src/game/loader/game_loader.cpp
        src/game/rules/intent.cpp
		src/game/rules/amounts.cpp
		src/game/rules/board.cpp
		src/game/rules/events.cpp
		src/game/rules/encounter.cpp
		src/game/rules/map.cpp
		src/game/rules/rewards.cpp
		src/game/rules/potions.cpp
		src/game/loader/potion_loader.cpp
        src/game/loader/relic_loader.cpp
		src/game/rules/relics.cpp
		src/game/rules/deck_ops.cpp
        src/game/rules/rooms.cpp
)
target_include_directories(game_core PUBLIC src)

add_executable(game src/main.cpp)
target_link_libraries(game PRIVATE raylib)

add_executable(console_test src/console_test.cpp)
target_link_libraries(console_test PRIVATE game_core)
target_compile_definitions(console_test PRIVATE DATA_DIR="${CMAKE_SOURCE_DIR}/data")

add_executable(console_game src/console_game.cpp)
target_link_libraries(console_game PRIVATE game_core)
target_compile_definitions(console_game PRIVATE DATA_DIR="${CMAKE_SOURCE_DIR}/data")

add_executable(check_data src/check_data.cpp)
target_link_libraries(check_data PRIVATE game_core)
target_compile_definitions(check_data PRIVATE DATA_DIR="${CMAKE_SOURCE_DIR}/data")

add_executable(viewer src/viewer.cpp)
target_link_libraries(viewer PRIVATE game_core raylib)
target_compile_definitions(viewer PRIVATE DATA_DIR="${CMAKE_SOURCE_DIR}/data")