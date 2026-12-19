# The Grabber Audio Cloud client's tests: a console program (GACloudTests).
#   cmake -B build -G Ninja && cmake --build build && ./build/GACloudTests_artefacts/Release/GACloudTests [server url]
# With a server url (a local one: node ../../server/test/local-server.mjs 8787) it also tests talking to the cloud.
# To reuse a JUCE already on disk: -DFETCHCONTENT_SOURCE_DIR_JUCE=<path to JUCE>
cmake_minimum_required (VERSION 3.22)
project (GACloudTests VERSION 1.0.0 LANGUAGES C CXX)
set (CMAKE_CXX_STANDARD 17)
if (NOT CMAKE_BUILD_TYPE)
    set (CMAKE_BUILD_TYPE Release)
endif()

include (FetchContent)
FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.10 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable (JUCE)

juce_add_module (${CMAKE_CURRENT_SOURCE_DIR}/../grabber_cloud)

juce_add_console_app (GACloudTests PRODUCT_NAME "GACloudTests" NEEDS_CURL TRUE)
target_sources (GACloudTests PRIVATE TestMain.cpp)
target_compile_definitions (GACloudTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_STANDALONE_APPLICATION=1)
target_link_libraries (GACloudTests PRIVATE grabber_cloud juce::juce_core juce::juce_cryptography
                       juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
