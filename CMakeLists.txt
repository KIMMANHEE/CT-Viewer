cmake_minimum_required(VERSION 3.21)

# ---------------------------------------------------------------------------
# CT DICOM Viewer  (MFC + DCMTK + VTK, Windows-only)
#
# Configure with vcpkg toolchain, e.g.:
#   cmake --preset vs2022
# See BUILD.md for the full build procedure (기획서 §8).
# ---------------------------------------------------------------------------

project(CTViewer CXX)

if(NOT WIN32)
  message(FATAL_ERROR
    "CTViewer targets MFC/VTK/DCMTK on Windows only. "
    "Build on Windows with Visual Studio (see BUILD.md).")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use MFC as a shared DLL (2). Requires the /MD runtime, which matches vcpkg's
# default triplet (x64-windows). Static MFC (1) would need x64-windows-static-md.
set(CMAKE_MFC_FLAG 2)
add_compile_definitions(_AFXDLL _UNICODE UNICODE)

# Our sources are UTF-8 (Korean comments, em dashes in placeholder strings).
# Without this MSVC falls back to the system code page (e.g. 949) and both warns
# (C4819) and mis-parses non-ASCII string literals (C2001 / C1057). /utf-8 tells
# MSVC the source (and execution) charset is UTF-8.
if(MSVC)
  add_compile_options(/utf-8)
endif()

# ---------------------------------------------------------------------------
# Dependencies (provided by vcpkg — see vcpkg.json / BUILD.md)
# ---------------------------------------------------------------------------
find_package(DCMTK CONFIG REQUIRED)

find_package(VTK CONFIG REQUIRED
  COMPONENTS
    CommonCore
    CommonDataModel
    FiltersCore
    ImagingCore
    ImagingColor
    IOImage
    InteractionImage        # vtkImageViewer2 / vtkResliceImageViewer
    InteractionStyle        # vtkInteractorStyleImage
    InteractionWidgets      # vtkDistanceWidget
    RenderingAnnotation     # vtkCornerAnnotation
    RenderingCore
    RenderingFreeType
    RenderingOpenGL2        # vtkWin32OpenGLRenderWindow / vtkGenericOpenGLRenderWindow
    RenderingUI             # vtkWin32RenderWindowInteractor
    RenderingVolume         # vtkVolume / vtkVolumeProperty / vtkSmartVolumeMapper
    RenderingVolumeOpenGL2  # on-screen volume rendering (needs vtk[opengl] feature)
)

# ---------------------------------------------------------------------------
# Sources
# ---------------------------------------------------------------------------
set(APP_SOURCES
  src/pch.cpp
  src/CTViewerApp.cpp
  src/CTViewerDoc.cpp
  src/MainFrame.cpp
  src/ViewportContainer.cpp
  src/VtkRenderView.cpp
  src/LeftPanel.cpp
  src/MeasurePanel.cpp
  src/DicomSeriesLoader.cpp
  src/CTViewer.rc
)

set(APP_HEADERS
  src/pch.h
  src/framework.h
  src/targetver.h
  src/Resource.h
  src/Theme.h
  src/CTViewerApp.h
  src/CTViewerDoc.h
  src/MainFrame.h
  src/ViewportContainer.h
  src/VtkRenderView.h
  src/LeftPanel.h
  src/MeasurePanel.h
  src/DicomSeriesLoader.h
  src/DicomTypes.h
  src/ViewEvents.h
)

add_executable(CTViewer WIN32 ${APP_SOURCES} ${APP_HEADERS})

target_include_directories(CTViewer PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${DCMTK_INCLUDE_DIRS}
)

# Precompiled header (matches the classic MFC pch.h/pch.cpp pair).
target_precompile_headers(CTViewer PRIVATE src/pch.h)

# Link DCMTK via its imported target: it carries full library paths and include
# dirs. The legacy ${DCMTK_LIBRARIES} lists bare names (ofstd, oflog, ...) with
# no directory, so the linker fails with LNK1104: cannot open 'ofstd.lib'.
target_link_libraries(CTViewer PRIVATE
  DCMTK::DCMTK
  ${VTK_LIBRARIES}
)

# VTK 9 object-factory init: required or renderers/interactors register nothing
# and the window shows up black. Must be called for every linked VTK module.
vtk_module_autoinit(TARGETS CTViewer MODULES ${VTK_LIBRARIES})

# Build as a Windows GUI subsystem app (WinMain provided by MFC).
set_target_properties(CTViewer PROPERTIES
  WIN32_EXECUTABLE ON
  VS_DPI_AWARE "PerMonitor"
)

# ---------------------------------------------------------------------------
# Deploy: copy required runtime DLLs next to the exe for the offline bundle (N1).
# On Windows this pulls DCMTK/VTK DLLs resolved from the imported targets.
# ---------------------------------------------------------------------------
add_custom_command(TARGET CTViewer POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    $<TARGET_RUNTIME_DLLS:CTViewer> $<TARGET_FILE_DIR:CTViewer>
  COMMAND_EXPAND_LISTS
)

# ---------------------------------------------------------------------------
# Install / packaging — offline standalone bundle (N1, N3). See DEPLOY.md.
#
#   cmake --build build --config Release
#   cmake --install build --config Release --prefix dist
#   cpack --config build/CPackConfig.cmake -C Release   # -> portable .zip
#
# IMPORTANT: package the RELEASE build. Debug CRT/MFC DLLs are not
# redistributable and are absent on a clean machine.
# ---------------------------------------------------------------------------
install(TARGETS CTViewer
  RUNTIME_DEPENDENCY_SET ctviewer_deps
  RUNTIME DESTINATION .)

# VTK / DCMTK (+ transitive) runtime DLLs next to the exe. Exclude Windows
# API-set stubs and anything under System32 (those come from the OS / the CRT
# redist handled below), so only the app-local third-party DLLs are bundled.
install(RUNTIME_DEPENDENCY_SET ctviewer_deps
  DESTINATION .
  PRE_EXCLUDE_REGEXES  "api-ms-win-.*" "ext-ms-.*"
  POST_EXCLUDE_REGEXES ".*[/\\\\][Ss]ystem32[/\\\\].*\\.dll")

# MSVC C runtime + MFC redistributables next to the exe. Release only — the
# module below refuses to copy the non-redistributable debug runtimes.
set(CMAKE_INSTALL_MFC_LIBRARIES TRUE)
set(CMAKE_INSTALL_UCRT_LIBRARIES TRUE)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP FALSE)
set(CMAKE_INSTALL_SYSTEM_RUNTIME_DESTINATION ".")
include(InstallRequiredSystemLibraries)

set(CPACK_GENERATOR "ZIP")
set(CPACK_PACKAGE_NAME "CTViewer")
set(CPACK_PACKAGE_VERSION "0.1.0")
set(CPACK_PACKAGE_FILE_NAME "CTViewer-${CPACK_PACKAGE_VERSION}-win64")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Offline Windows CT DICOM viewer (MFC + DCMTK + VTK)")
include(CPack)
