set(DSP ../Source/DSP/Rig.cpp ../Source/DSP/Drive.cpp ../Source/DSP/Modulation.cpp)

juce_add_console_app(Prism73_EngineTest PRODUCT_NAME "Prism73_EngineTest")
target_sources(Prism73_EngineTest PRIVATE EngineTest.cpp ${DSP})
target_compile_definitions(Prism73_EngineTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(Prism73_EngineTest PRIVATE juce::juce_dsp juce::juce_audio_formats juce::juce_recommended_config_flags)

juce_add_console_app(Prism73_Snapshot PRODUCT_NAME "Prism73_Snapshot")
target_sources(Prism73_Snapshot PRIVATE Snapshot.cpp ${DSP}
    ../Source/PluginProcessor.cpp ../Source/PluginEditor.cpp
    ../Source/GUI/StompLookAndFeel.cpp ../Source/GUI/StompComponents.cpp)
target_include_directories(Prism73_Snapshot PRIVATE ../Source)
target_compile_definitions(Prism73_Snapshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(Prism73_Snapshot PRIVATE juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
