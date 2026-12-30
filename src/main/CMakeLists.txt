cmake_minimum_required(VERSION 3.28)

target_sources(${MODULE_NAME} PRIVATE
    "AssemblyAssets.cpp"
    "AssemblyReferences.cpp"
    "BrowserTreeCtrl.cpp"
    "EditorFrame.cpp"
    "ImageBufferWx.cpp"
    "ImageList.cpp"
    "main.cpp"
    "MainFrame.cpp"
)

if(WIN32)
    target_link_libraries(${MODULE_NAME} PRIVATE bcrypt)
endif()
