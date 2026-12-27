juce_add_gui_app(Mibase
    PRODUCT_NAME "Mibase"
    VERSION ${PROJECT_VERSION}
    COMPANY_NAME "Carmen113music"
    BUNDLE_ID "com.carmen113music.mibase"
    # 1.95: al Mac, sense aquest permís el micròfon i les entrades de la targeta graven silenci.
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Mibase necessita les entrades d'àudio per gravar."
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/recursos/icona.png")

target_sources(Mibase PRIVATE
    src/Main.cpp
    src/ServeiAudio.cpp
    src/FilsAudio.cpp
    src/PantallaDiagnostic.cpp
    src/NavegadorCarpetes.cpp
    src/FinestraProjecteNou.cpp
    src/PantallaInici.cpp
    src/VistesEstudi.cpp
    src/PantallaEstudi.cpp
    src/PianoRoll.cpp
    src/PanellHarmonia.cpp
    src/EscanerPlugins.cpp
    src/Plugins.cpp
    src/FinestraReverb.cpp
    src/FinestraDinamica.cpp
    src/FinestraDelay.cpp
    src/FinestraSaturacio.cpp
    src/FinestraDrive.cpp
    src/FinestraEvolve.cpp
    src/FinestraBump.cpp
    src/FinestraOneKnob.cpp
    src/FinestraGuitarRack.cpp
    src/FinestraSubBass.cpp
    src/FinestraFont.cpp
    src/FinestraSongCreator.cpp
    src/FinestraGuitarraSola.cpp
    src/FinestraExtractor.cpp
    src/FinestraVisible.cpp
    src/FinestraAfinador.cpp
    src/FinestraAssaig.cpp
    src/FinestraLead.cpp
    src/FinestraAtmos.cpp
    src/FinestraNeo.cpp
    src/FinestraVintage.cpp
    src/FinestraVocal.cpp
    src/FinestraLimitador.cpp
    src/FinestraVocalStudio.cpp
    src/PanellsMaster.cpp
    src/PanellReferencies.cpp
    src/FinestraFlotant.cpp
    src/FinestraEq.cpp
    src/EditorAutomatitzacio.cpp
    src/EditorVeu.cpp
    src/EditorSampler.cpp)

target_compile_definitions(Mibase PRIVATE
    MIBASE_VERSIO="${PROJECT_VERSION}"
    JUCE_APPLICATION_NAME_STRING="Mibase"
    JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_DIRECTSOUND=0
    JUCE_WASAPI=1
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=0
    JUCE_PLUGINHOST_LADSPA=0)

if(WIN32)
    # ASIO amb el kit oficial de Steinberg que tenim a extern/asiosdk (GPLv3).
    target_compile_definitions(Mibase PRIVATE JUCE_ASIO=1 JUCE_ASIO_USE_EXTERNAL_SDK=1)
    target_include_directories(Mibase PRIVATE ${CMAKE_SOURCE_DIR}/extern/asiosdk/common)
endif()

if(MSVC)
    target_compile_options(Mibase PRIVATE /utf-8)
endif()

# 1.52: els pesos de la xarxa de bateria (ADTOF, CC BY-NC-SA 4.0) dins del programa
# 1.63: l'ambient de les cançons (MusiCNN i classificadors d'Essentia, CC BY-NC-SA 4.0)
juce_add_binary_data(MibaseDades SOURCES ${CMAKE_SOURCE_DIR}/motor/dades/adtof_bateria.bin ${CMAKE_SOURCE_DIR}/motor/dades/essentia_ambient.bin)

target_link_libraries(Mibase
    PRIVATE
        MibaseDades
        mibase_motor
        juce::juce_audio_devices
        juce::juce_audio_formats
        juce::juce_audio_processors
        juce::juce_gui_basics
        juce::juce_data_structures
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
