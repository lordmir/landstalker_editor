cmake_minimum_required(VERSION 3.28)

target_sources(${MODULE_NAME} PRIVATE
    "AudioBankMappingFrame.cpp"
    "AudioPoolYaml.cpp"
    "AudioTransport.cpp"
    "CubePlayback.cpp"
    "CubePreview.cpp"
    "InstrumentParamsFrame.cpp"
    "MidiWriter.cpp"
    "AudioSequenceEditorFrame.cpp"
    "SampleEditorFrame.cpp"
    "SoundEventEditDialog.cpp"
    "SoundEventFormat.cpp"
    "SoundEventListColumn.cpp"
    "SoundEventMidi.cpp"
    "YamlIo.cpp"
    "YmInstrumentEditorFrame.cpp"
)
