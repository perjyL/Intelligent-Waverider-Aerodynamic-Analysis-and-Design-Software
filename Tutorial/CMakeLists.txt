project(Tutorial)

OCCT_INCLUDE_CMAKE_FILE (adm/cmake/occt_toolkit_prepare_sample)
include_directories("${CMAKE_SOURCE_DIR}/${RELATIVE_DIR}/Interface/src")
include_directories("${CMAKE_SOURCE_DIR}/${RELATIVE_DIR}/Common/src")
OCCT_INCLUDE_CMAKE_FILE (adm/cmake/occt_toolkit)
OCCT_INCLUDE_CMAKE_FILE (adm/cmake/occt_toolkit_prepare_sample)

ADD_DEFINITIONS(-DNO_COMMONSAMPLE_EXPORTS -DNO_IESAMPLE_EXPORTS)

find_package(Qt5 REQUIRED COMPONENTS Widgets)

qt5_wrap_cpp(MOC_SRCS
    ApplicationCommon.h
    DesignAnalysisDialog.h
    GenerativeDesignWidget.h
    WRPointCloudReader.h
)

add_executable(myapp
    main.cpp
    ApplicationCommon.cpp
    DesignAnalysisDialog.cpp
    GenerativeDesignWidget.cpp
    WRPointCloudReader.cpp
    ${MOC_SRCS}
)

target_link_libraries(myapp Qt5::Widgets)


