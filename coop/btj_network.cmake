# Included AFTER the stock runtime and title targets have been defined.
if(NOT TARGET recomp_net)
    message(FATAL_ERROR "BTJ network profile requires the pinned recomp_net target")
endif()
if(NOT DEFINED BTJ_EXPECT_ICE)
    message(FATAL_ERROR "BTJ_EXPECT_ICE must be specified")
endif()
if((BTJ_EXPECT_ICE AND NOT RNET_ENABLE_ICE) OR
   (NOT BTJ_EXPECT_ICE AND RNET_ENABLE_ICE))
    message(FATAL_ERROR "BTJ transport profile and recomp_net ICE configuration disagree")
endif()
add_executable(btj_network_capability "${CMAKE_CURRENT_LIST_DIR}/btj_network_capability.c")
target_link_libraries(btj_network_capability PRIVATE recomp_net)
if(BTJ_EXPECT_ICE)
    find_package(CURL 8.14 REQUIRED)
    target_sources(btj_network_capability PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/psxrecomp/runtime/src/btj_wss.c")
    target_include_directories(btj_network_capability PRIVATE
        "${CMAKE_CURRENT_LIST_DIR}/psxrecomp/runtime/src")
    target_link_libraries(btj_network_capability PRIVATE CURL::libcurl)
    target_compile_definitions(btj_network_capability PRIVATE BTJ_EXPECT_ICE=1 BTJ_EXPECT_WSS=1)
else()
    target_compile_definitions(btj_network_capability PRIVATE BTJ_EXPECT_ICE=0)
endif()
