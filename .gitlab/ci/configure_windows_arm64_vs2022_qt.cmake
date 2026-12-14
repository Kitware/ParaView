# No device to test this.
set(PARAVIEW_PLUGIN_ENABLE_pvNVIDIAIndeX OFF CACHE BOOL "")

# Would require adding OpenXR Arm support on VTK. Currently not planned.
set(PARAVIEW_XRInterface_OpenXR_Support OFF CACHE BOOL "")
set(VTK_MODULE_ENABLE_VTK_RenderingOpenXR NO CACHE STRING "")

include("${CMAKE_CURRENT_LIST_DIR}/configure_windows_vs2022.cmake")
