cmake_minimum_required(VERSION 3.22)
project(MeowFlipper VERSION 0.1.1 LANGUAGES C CXX)
include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.16-security GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(juce)
FetchContent_Declare(cat_ui GIT_REPOSITORY https://github.com/SpeakingColors/cat-ui GIT_TAG 1d4a178495bd60867160cf737dfc72992dc78658)
FetchContent_MakeAvailable(cat_ui)

juce_add_plugin(MeowFlipper
    COMPANY_NAME "Studio 87" BUNDLE_ID io.github.speakingcolors.meowflipper PLUGIN_MANUFACTURER_CODE Spco PLUGIN_CODE Mfli
    FORMATS VST3 Standalone PRODUCT_NAME "Meow Flipper"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon/meowflipper-512.png" ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/packaging/icon/meowflipper-256.png"
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE VST3_CATEGORIES Fx Reverb COPY_PLUGIN_AFTER_BUILD FALSE)
juce_add_binary_data(FlipperData SOURCES assets/fonts/BarlowCondensed-Medium.ttf assets/fonts/BarlowCondensed-SemiBold.ttf assets/fonts/BarlowCondensed-Bold.ttf assets/fonts/JetBrainsMono-Regular.ttf packaging/icon/meowflipper.svg)
set_target_properties(FlipperData PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_sources(MeowFlipper PRIVATE src/Processor.cpp src/Editor.cpp)
target_include_directories(MeowFlipper PRIVATE src)
target_compile_features(MeowFlipper PUBLIC cxx_std_17)
target_compile_definitions(MeowFlipper PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_MP3AUDIOFORMAT=1)
target_link_libraries(MeowFlipper PRIVATE FlipperData cat_ui juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(MSVC)
  target_compile_options(MeowFlipper PUBLIC /utf-8)
endif()

enable_testing()
add_executable(engine_test tests/engine_test.cpp)
target_include_directories(engine_test PRIVATE src)
target_compile_features(engine_test PRIVATE cxx_std_17)
add_test(NAME engine_test COMMAND engine_test)

# the real window, drawn to a picture with sound running through it (screenshots, manual, tests)
juce_add_console_app(window_test PRODUCT_NAME "window_test")
target_sources(window_test PRIVATE tests/window_test.cpp)
target_include_directories(window_test PRIVATE $<TARGET_PROPERTY:MeowFlipper,INCLUDE_DIRECTORIES>)
target_compile_definitions(window_test PRIVATE $<TARGET_PROPERTY:MeowFlipper,COMPILE_DEFINITIONS>)
target_compile_features(window_test PRIVATE cxx_std_17)
target_link_libraries(window_test PRIVATE MeowFlipper)
