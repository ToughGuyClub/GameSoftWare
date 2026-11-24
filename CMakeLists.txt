cmake_minimum_required(VERSION 3.20)
project(GameSoftWare LANGUAGES C CXX)
if(NOT WIN32 OR NOT MSVC)
    message(FATAL_ERROR "This game currently requires Windows and MSVC (GDI/WIC/Winsock). GLFW itself is portable.")
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw-3.4 EXCLUDE_FROM_ALL)
add_library(glew_static STATIC third_party/glew-2.1.0/src/glew.c)
target_include_directories(glew_static PUBLIC third_party/glew-2.1.0/include)
target_compile_definitions(glew_static PUBLIC GLEW_STATIC)
target_link_libraries(glew_static PUBLIC opengl32)
set(GAME_DIR "${CMAKE_CURRENT_SOURCE_DIR}/BaseProject_SE/SimpleGame")
add_executable(SimpleGame
    "${GAME_DIR}/MonitorSnapshot.cpp"
    "${GAME_DIR}/MonitorServer.cpp"
    "${GAME_DIR}/TutorialMonitor.cpp"
    "${GAME_DIR}/Actor.cpp"
    "${GAME_DIR}/SceneGraph.cpp"
    "${GAME_DIR}/SceneGraphRender.cpp"
    "${GAME_DIR}/GameActors.cpp"
    "${GAME_DIR}/CharacterAwareness.cpp"
    "${GAME_DIR}/TutorialContacts.cpp"
    "${GAME_DIR}/TutorialExpedition.cpp"
    "${GAME_DIR}/NpcBehavior.cpp"
    "${GAME_DIR}/VillageInteraction.cpp"
    "${GAME_DIR}/VillageActors.cpp"
    "${GAME_DIR}/TutorialScene.cpp"
    "${GAME_DIR}/Renderer.cpp"
    "${GAME_DIR}/TutorialLevel.cpp"
    "${GAME_DIR}/LevelOne.cpp"
    "${GAME_DIR}/LevelOneHud.cpp"
    "${GAME_DIR}/WorldLayout.cpp"
    "${GAME_DIR}/RuntimeCache.cpp"
    "${GAME_DIR}/RendererModels.cpp"
    "${GAME_DIR}/SimpleGame.cpp"
)
target_compile_features(SimpleGame PRIVATE cxx_std_14)
target_compile_options(SimpleGame PRIVATE /utf-8 /W3)
target_compile_definitions(SimpleGame PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
target_link_libraries(SimpleGame PRIVATE glfw glew_static ws2_32 windowscodecs gdi32 user32 shell32 ole32 oleaut32 uuid advapi32)
set_property(TARGET SimpleGame PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "$<TARGET_FILE_DIR:SimpleGame>")
add_custom_command(TARGET SimpleGame POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${GAME_DIR}/Assets" "$<TARGET_FILE_DIR:SimpleGame>/Assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${GAME_DIR}/Monitor" "$<TARGET_FILE_DIR:SimpleGame>/Monitor"
    VERBATIM)
install(TARGETS SimpleGame RUNTIME DESTINATION .)
install(DIRECTORY "${GAME_DIR}/Assets" "${GAME_DIR}/Monitor" DESTINATION .)
install(FILES third_party/README.md DESTINATION licenses)
install(FILES third_party/glfw-3.4/LICENSE.md DESTINATION licenses RENAME GLFW.txt)
install(FILES third_party/glew-2.1.0/LICENSE.txt DESTINATION licenses RENAME GLEW.txt)
