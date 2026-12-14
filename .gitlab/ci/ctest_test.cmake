include("${CMAKE_CURRENT_LIST_DIR}/gitlab_ci.cmake")

# Read the files from the build directory.
ctest_read_custom_files("${CTEST_BINARY_DIRECTORY}")

# Pick up from where the configure left off.
ctest_start(APPEND)

include(ProcessorCount)
ProcessorCount(nproc)
if (NOT "$ENV{CTEST_MAX_PARALLELISM}" STREQUAL "")
  if (nproc GREATER "$ENV{CTEST_MAX_PARALLELISM}")
    set(nproc "$ENV{CTEST_MAX_PARALLELISM}")
  endif ()
endif ()

# Default to a reasonable test timeout.
set(CTEST_TEST_TIMEOUT 100)

set(test_exclusions)

list(APPEND test_exclusions
  # see paraview/paraview#21440
  "\\.TraceExodus$"
  # see https://gitlab.kitware.com/paraview/paraview/-/issues/22349
  "\\.SplitViewTrace$"
  # see https://gitlab.kitware.com/paraview/paraview/-/issues/22478
  "\\.BivariateTextureRepresentation$"
  # see https://gitlab.kitware.com/paraview/paraview/-/issues/22694
  "\\.HyperTreeGridObliquePlaneCutter$"
  # Random segfault that would require deep investigation
  # https://gitlab.kitware.com/paraview/paraview/-/issues/21484
  "\\.ColorOpacityTableEditing$"
  # https://gitlab.kitware.com/paraview/paraview/-/issues/21656
  "\\.ShaderReplacements$"
  # https://gitlab.kitware.com/paraview/paraview/-/issues/21752
  "\\.ComparativeViewOverlay$"
  # https://gitlab.kitware.com/paraview/paraview/-/issues/17941
  "^paraviewPython-TestGeometryBoundsClobber$"
  # https://gitlab.kitware.com/paraview/paraview/-/work_items/23469
  "^paraviewPython-FidesWriterAdiosConfig$"
  )

if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "_mpi")
  # tests that have issues in parallel
  list(APPEND test_exclusions
    # see paraview/paraview#20740
    "pvcs\\.ExplicitStructuredGridReal$"
    "pvcrs\\.ExplicitStructuredGridReal$"

    # see paraview/paraview#20741
    "pvcs\\.CategoricalAutomaticAnnotations$"
    "pvcrs\\.CategoricalAutomaticAnnotations$"

    # see https://gitlab.kitware.com/paraview/paraview/-/issues/23071
    "pvcs\\.LagrangianParticleTrackerParallelDistributed$"
    "pvcrs\\.LagrangianParticleTrackerParallelDistributed$"
    "pvcs\\.LagrangianParticleTrackerParallel$"
    "pvcrs\\.LagrangianParticleTrackerParallel$"
    "ParaViewExample-Plugins/LagrangianIntegrationModel$"

    # see https://gitlab.kitware.com/paraview/paraview/-/issues/23183
    # See also, the "^paraviewPython-Batch-VolumeCellSelection$" exclusion below
    # in the "macos" exclusions.
    "^paraviewPython-MPI-Batch-VolumeCellSelection$"
  )
endif()

if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "fedora")
  list(APPEND test_exclusions
    # These tests all seem to have some problem with the rendering order of
    # some components of the scenes that are being tested. Needs investigation.
    # https://gitlab.kitware.com/vtk/vtk/-/issues/18098
    "\\.BlockLinkedSelection$"
    "\\.BoxWidget$"
    "\\.CTHAMRClip$"
    "\\.MultiSliceWavelet$"
    "\\.NonConvexPolygon$"
    "\\.SelectionLinkMultiple$"
    "\\.SelectionModifiersBlocks$"
    "\\.SpreadSheet1$"
    "\\.VolumeCrop$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22352
    "\\.FeatureEdgesFilterHTG$"
    "\\.FeatureEdgesRepresentationHTG$"

    # Transfer function image corruption
    # https://gitlab.kitware.com/paraview/paraview/-/issues/21428
    "\\.TransferFunction2DYScalars$"

    # "Structure does not match. You must use CopyStructure before calling this
    # method."
    # https://gitlab.kitware.com/paraview/paraview/-/issues/20692
    "^pvcrs\\.VisItBridgeLAMMPSDump$"
    "^pvcrs\\.VisItBridgeLAMMPSDump2$"
    "^pvcs\\.VisItBridgeLAMMPSDump$"
    "^pvcs\\.VisItBridgeLAMMPSDump2$"

    # Some X sync issue causing the images to be capture with
    # incorrect size, ignore for now.
    "\\.MultiSliceMultiBlock$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/21752
    "\\.ComparativeViewOverlay$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22427
    "pqCoreKeySequences$"
    "pqWidgetspqTextEditTest$"
    "pv\\.ComputeArrayMagnitudeSetting$"
    "TestPythonView$"
    "pv\\.TooltipCopy$"
    "pv\\.TooltipHideInfo$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22801
    # There are warnings about initialization order confusion, but there are
    # then GL context errors. Not sure if these are related.
    "^paraviewPython-TestCatalystClient$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22598
    "^pv\\.HelpWindowHistory$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22600
    "\\.DigitalRockPhysicsAnalysisFilter$"
    "\\.DigitalRockPhysicsExplodeFilter$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22601
    "\\.ConvertToMolecule$"

    # Timeouts https://gitlab.kitware.com/paraview/paraview/-/issues/20108
    "^ParaViewExample-Catalyst$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/21462
    "\\.UndoRedo1"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22743
    "^pv.SimpleSSHServerTermExec$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23073
    "^pvcrs\\.AMReXParticlesReader$"
    "^pvcrs\\.ComputeConnectedSurfaceProperties$"
    "^pvcrs\\.CONVERGECFDReaderWithVisItBridge$"
    "^pvcrs\\.EDLWithSubsampling$"
    "^pvcrs\\.ExtractLevel$"
    "^pvcrs\\.FidesReaderADIOS2$"
    "^pvcrs\\.Glyph3DRepresentation$"
    "^pvcrs\\.LoadState$"
    "^pvcrs\\.MemoryInspectorPanel$"
    "^pvcrs\\.MultiBlockInspectorMultiBlock$"
    "^pvcrs\\.OctreeImageFilters$"
    "^pvcrs\\.OMFReader$"
    "^pvcrs\\.PropertyLink$"
    "^pvcrs\\.ReadPartitionedCGNS$"
    "^pvcrs\\.SelectedProxyPanelVisibility$"
    "^pvcrs\\.TestGroupDataFromTimeSeries$"
    "^pvcrs\\.TestOpacityRendering$"
    "^pvcrs\\.UnstructuredVolumeRenderingVectorComponent$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23192
    "\\IndeXRepresentation$"

    # https://gitlab.kitware.com/paraview/paraview/-/work_items/23425
    "^pvcs.TabbedViews$"
    "^pvcrs.TabbedViews$"
    "^pvcs-tile-display.TileDisplaySplitView-2x2$"
  )

  if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "_asserts")
    # https://gitlab.kitware.com/paraview/paraview/-/issues/23180
    list(APPEND test_exclusions
      ## Missing widgets
      # PropertiesFrame/ProxyPanel
      "^pv\\.BagPlots$"
      "^pv\\.FunctionalBagPlots$"
      "^pv\\.ExportSpreadsheetFormatting$"
      "^pv\\.PartialArrayInLineChart$"
      "^pv\\.ThresholdTable$"
      "^(pv|pvcs|pvcrs)\\.CSVPreview$"
      "^(pv|pvcs|pvcrs)\\.StringInLineChartView$"
      "^(pv|pvcs|pvcrs)\\.SeriesPreset$"
      "^(pv|pvcs|pvcrs)\\.SeriesPresetRegexp$"
      "^(pv|pvcs|pvcrs)\\.HistogramKernelSmoothing$"
      "^(pv|pvcs|pvcrs)\\.PlotMatrixViewDensityMaps$"
      "^pv\\.ExportSceneSpreadSheetView2$"
      "^(pv|pvcs)\\.ExportSelectionToCSV$"
      # DisplayFrame/ProxyPanel
      "^(pv|pvcs|pvcrs)\\.ColorAnnotationsVisibilitiesAndOpacities$"
      "^(pv|pvcs|pvcrs)\\.XYBarChart$"
      # ProxyPanel/ShowLegend
      "^(pv|pvcs|pvcrs)\\.TableHistogram$"
      # ProxyPanel/XYColumn
      "^(pv|pvcs|pvcrs)\\.SaveTSV$"

      ## Frame numbering
      # expect: Frame.5, actual: Frame.1 or Frame.2
      "^(pv|pvcs|pvcrs)\\.ExportLinePlotToCSV$"
      "^(pv|pvcs|pvcrs)\\.SelectionLinkHistogram$"
      "^ParaViewExample-Plugins/DockWidgetCustomProxy$"
      # expect: Frame.5, actual: Frame.0
      "^pv\\.BagPlotsSelection$"
      # expect: Frame.2, actual: Frame.0
      "^pv\\.DelimitedTextReader$"
      "^(pv|pvcs|pvcrs)\\.SaveCSV$"
      "^(pv|pvcs|pvcrs)\\.SaveMultiBlockCSV$"
      "^(pv|pvcs|pvcrs)\\.SaveTXT$"
      "^(pv|pvcs|pvcrs)\\.PlotMatrixViewArraySelection$"
      "^(pv|pvcs|pvcrs)\\.PlotMatrixViewParameters$"
      "^(pv|pvcs|pvcrs)\\.TraceExportAndSaveData$"
      # expect: Frame.1, actual: Frame.0
      "^pv\\.BagPlotMatrixView$"
      "^(pv|pvcs|pvcrs)\\.PointChartView$"
      # Something else frame related
      "^pv\\.DynamicFieldDataDomain$"

      ## Baseline failures
      "^(pv|pvcs|pvcrs)\\.ParallelCoordinatesView$"
      "^(pvcs|pvcrs)\\.PreviewFontScaling$"

      ## Invalid widget values
      # Invalid items
      "^pv\\.ExportFilteredColumnsSpreadsheet$"
      "^(pv|pvcs|pvcrs)\\.SelectionLinkParallelCoordinatesView$"
      # "Cylinders" is not defined
      # Also had a frame failure, but may just be fallout of missing value.
      "^pv\\.PythonCalculatorInput$"
      # expect: "Row Data", actual: "Cell Data"
      "^(pv|pvcs|pvcrs)\\.CalculatorInput$"

      ## Timeouts
      "^(pv|pvcs|pvcrs)\\.LANLLoadSESAME$"
      "^(pv|pvcs|pvcrs)\\.EnSight$"
      "^(pv|pvcs|pvcrs)\\.PlotDataOverTime-NonDistributed$"

      ## Memory corruption
      # free(): invalid next size (fast)
      "^CDIReaderPlugin::pvcs\\.CDIDimensionsTest$"
    )
  endif ()

  if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "static")
    list(APPEND test_exclusions
      # https://gitlab.kitware.com/paraview/paraview/-/issues/22398
      "^ParaViewExample-Catalyst2/PythonFullExample$"
      "^ParaViewExample-Catalyst2/PythonSteeringExample$")
  endif ()

  if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "viskoresoverride")
    list(APPEND test_exclusions
      # https://gitlab.kitware.com/paraview/paraview/-/issues/22941
      "^pv\\.AdaptiveResampleToImage$"
      "^pvcs\\.AdaptiveResampleToImage$")
  endif ()

  if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "_qt")
    list(APPEND test_exclusions
      # Test fails when PARAVIEW_ENABLE_VISITBRIDGE is ON (it doesn't know which Fluent reader to chose)
      "FluentReaderZoneSelection$")
  endif ()

endif ()

if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "macos")
  list(APPEND test_exclusions
    # https://gitlab.kitware.com/paraview/paraview/-/issues/22674
    "^paraviewPython-Batch-TestStereoSaveScreenshot$"
    "^paraviewPython-TestStereoSaveScreenshot$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22800
    "^paraviewPython-SaveTransparentImages$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22676
    "^paraviewPython-TestHTG3DContourPolyhedron$"
    "^paraviewPython-TestHTGContourMonoHT$"
    "^paraviewPython-TestHTGContourVoxelsPolyhedron$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22696
    "^pv\\.LagrangianSurfaceHelperComposite$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22827
    # Unclassified
    "^pv\\.BivariateNoiseRepresentation$"

    # macOS 15+ local network permission requests. New macOS requires
    # applications to get user permission to access localhost network
    # resources. There is no good way to automate answering these dialogs in CI
    # jobs. Until there is a resolution, skip network-based tests.
    "^pvcs\\."
    "^pvcrs\\."
    # Plugin tests.
    "::pvcs\\."
    "::pvcrs\\."

    # see https://gitlab.kitware.com/paraview/paraview/-/issues/23183
    # See also the "^paraviewPython-MPI-Batch-VolumeCellSelection$" exclusion
    # in the "_mpi" list above.
    "^paraviewPython-Batch-VolumeCellSelection$"

    # see https://gitlab.kitware.com/paraview/paraview/-/work_items/23247
    # Python libraries do not load properly for this test.
    "ParaViewExample-CustomApplications/ServerManagerRemoteConnection"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23349
    # Selection issues
    "^ParaView::RemotingApplicationPython-PythonSelection$"
    "^pv\\.SelectionLinkScripting$"
    "^pv\\.InteractiveSelection$"
    "^pv\\.SelectionModifiersCells$"
    "^pv\\.TestSelectionOnMultipiece$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23350
    # HTG rendering issues.
    "^pv\\.HyperTreeGridAxisClip$"
    "^pv\\.HyperTreeGridAxisReflection$"
    "^pv\\.HyperTreeGridCellCenters$"
    "^pv\\.HyperTreeGridDepthLimiter$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23351
    # Missing triangles in a sphere.
    "^pv\\.AMRCutPlane$" # missing bits of circular widget
    "^pv\\.AxisAlignedReflect$"
    "^pv\\.FindDataPartialArrays$"
    "^pv\\.GlyphUseCellCenters$"
    "^pv\\.OrderedGroupDatasets$"
    "^pv\\.PolygonCellSelection$"
    "^pv\\.RegionIds$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23352
    # Texture oddities.
    "^pv\\.MultiBlockInspectorMultiBlock$"
    "^pv\\.RandomAttributes$"
    "^pv\\.ResetToVisibleRange$"
    "^pv\\.TestBoundaryMeshQuality$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23353
    # Miscellaneous failures
    # Wrong colors and box axes are present.
    "^pv\\.PropertyConversion2$"
    # Points are squashed and stretched.
    "^pv\\.PythonAlgorithmReadersAndWriters$"
    # Times out on an `actionZoomToData` action.
    "^pv\\.RectilinearVolumeRendering$"
    # Shows a sphere on a gradient background; should be a solid color?
    "^pv\\.RemoteRendering$"
    # Angled text is bold.
    "^pv\\.TestParallelProjectionAnnotations$"
    # Times out activating the View menu.
    # Animation playback is wrong?
    "^ParaView::RemotingApplicationPython-PythonAnimationTrack$"
    # Timeouts
    "^pv\\.AdaptiveResampleToImage$"
    "^pv\\.PBRSpheres$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/21786
    "^pv\\.MultipleColorOnSelection"
    "^pvcs\\.MultipleColorOnSelection"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/21462
    "\\.UndoRedo1"

    # Transfer function image corruption
    # https://gitlab.kitware.com/paraview/paraview/-/issues/21428
    "\\.TransferFunction2DYScalars$"

    # Timeout when loading hdri
    # https://gitlab.kitware.com/paraview/paraview/-/work_items/23364
    "^pv\\.SkyboxBlur$"
    "^pv\\.TestSkyboxRotation$"
    )
endif ()

if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "macos_arm64")
  list(APPEND test_exclusions
    # https://gitlab.kitware.com/paraview/paraview/-/issues/22827
    # Unclassified
    "^pv\\.DecimatePolyline$"
    "^pvcrs\\.DecimatePolyline$"
    "^pvcs\\.DecimatePolyline$"
    "^pv\\.UndoRedo1$"
    "^pvcrs\\.UndoRedo1$"
    "^pvcs\\.UndoRedo1$"
    # Uninvestigated segfault
    "^pv\\.MoleculeBonds$"
    # https://gitlab.kitware.com/paraview/paraview/-/issues/22823
    # Floating point subtleties
    "^pv\\.AnimateProperty$"
    "^pvcrs\\.AnimateProperty$"
    "^pvcs\\.AnimateProperty$"
    # https://gitlab.kitware.com/paraview/paraview/-/issues/22824
    # The following tests seem to have some geometry differences too
    "^pv\\.AxisAlignedCutterMBHierarchy$"
    "^pvcrs\\.AxisAlignedCutterMBHierarchy$"
    "^pvcs\\.AxisAlignedCutterMBHierarchy$"
    "^pv\\.AxisAlignedCutterPDCNoHierarchy$"
    "^pvcrs\\.AxisAlignedCutterPDCNoHierarchy$"
    "^pvcs\\.AxisAlignedCutterPDCNoHierarchy$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23348
    # Chart texture oddities.
    "^Catalyst::Workflow::BatchExecute::Validate.WaveletHistogramExtracts$"
    "^Catalyst::Workflow::ParaView::Validate.WaveletHistogramExtracts$"
    "^Catalyst::Workflow::WaveletMiniApp::Validate\\.WaveletHistogramExtracts$"
    "^ParaView::RemotingApplicationPython-SaveScreenshot$"
    )
endif ()

if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "macos_x86_64")
  list(APPEND test_exclusions
    # https://gitlab.kitware.com/paraview/paraview/-/issues/23353
    # Timeouts
    "\\.WaveletVolumeRenderWithCinema$"
    "^pv\\.SaveStateAndScreenshot$"
    "^pv\\.SelectionLinkConverted$"
    "^pv\\.TransferFunctionResetOnVisibilityChange$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/23351
    # Missing triangles in a sphere.
    "^pv\\.HyperTreeGridMultipleClip$"
    "^ParaViewExample-Plugins/LiveSource$"
    )
endif ()

if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "windows")
  if ("$ENV{CMAKE_CONFIGURATION}" MATCHES "arm64")
    # https://gitlab.kitware.com/paraview/paraview/-/work_items/23478
    # Rendering/scaling issue on (Windows) Arm
    list(APPEND test_exclusions
      "^pv\\.LoadConversions$"
      "^pv\\.SandiaLoadSESAME$"
      "^pv\\.ViewThresholding$"
      "^pv\\.AVIWriter$"
      "^pv\\.ChartDefaultSettings$"
      "^pv\\.SelectionEditor$"
      "^pv\\.Preview$"
      "^pv\\.PlotOverLine_3d$"
      "^pv\\.NestedViews$"
      "^pv\\.AnnulusWidget$"
      "^pv\\.ConeWidget$"
      "^pv\\.IOSSCellGridHCurl$"
      "^pv\\.4AxesContextView$"
      "^pv\\.IOSSCellGridHDiv$"
      "^pv\\.TransferFunction2D$"
      "^pv\\.ColorOpacityEditorFreehandDrawing$"
      "^pv\\.ComparativeVisPanel$"
      "^pv\\.TransferFunction2DYScalars$"
      "^pv\\.MultiSliceWavelet$"
      "^pv\\.SelectionLinkReactionNonConverted$"
      "^pvcs\\.AnnulusWidget$"
      "^pvcs\\.ConeWidget$"
      "^pvcs\\.IOSSCellGridHCurl$"
      "^pvcs\\.4AxesContextView$"
      "^pvcs\\.IOSSCellGridHDiv$"
      "^pvcs\\.TransferFunction2D$"
      "^pv\\.Glyph3DCullingAndLOD$"
      "^pvcs\\.ComparativeVisPanel$"
      "^pvcs\\.ColorOpacityEditorFreehandDrawing$"
      "^pvcs\\.MultiSliceWavelet$"
      "^pvcs\\.SelectionLinkReactionNonConverted$"
      "^pvcs\\.AVIWriter$"
      "^pvcs\\.Glyph3DCullingAndLOD$"
      "^pvcs\\.ChartDefaultSettings$"
      "^pvcs\\.SelectionEditor$"
      "^pvcs\\.Preview$"
      "^pvcs\\.NestedViews$"
      "^pvcrs\\.AnnulusWidget$"
      "^pvcrs\\.ConeWidget$"
      "^pvcrs\\.IOSSCellGridHCurl$"
      "^pvcrs\\.4AxesContextView$"
      "^pvcrs\\.IOSSCellGridHDiv$"
      "^pvcrs\\.ComparativeVisPanel$"
      "^pvcrs\\.SelectionLinkReactionNonConverted$"
      "^pvcrs\\.AVIWriter$"
      "^pvcrs\\.Glyph3DCullingAndLOD$"
      "^pvcrs\\.ChartDefaultSettings$"
      "^pvcrs\\.Preview$"
      "^pvcrs\\.NestedViews$"
      "^ParaViewExample-Plugins/MultiOutputPortReader$"
      "^pv\\.LANLLoadSESAME$"
      "^pv\\.CalculatorInput$"
      "^pv\\.SelectionLinkHistogram$"
      "^pvcs\\.CalculatorInput$"
      "^pvcs\\.SelectionLinkHistogram$"
      "^pvcrs\\.CalculatorInput$"
      "^pvcrs\\.SelectionLinkHistogram$"
      )
  endif ()
  list(APPEND test_exclusions
    # See https://gitlab.kitware.com/paraview/paraview/-/issues/20282
    "\\.ColorByCellDataStringArray$"
    "\\.IndexedLookupInitialization$"
    "\\.LoadStateMultiView$"
    "\\.PreviewFontScaling$"
    "\\.SelectPointsTrace$"
    "\\.UnstructuredVolumeRenderingVectorComponent$"
    "^pv\\.CompositeSurfaceSelection$"
    "^pv\\.ExportFilteredColumnsSpreadsheet$"
    "^pv\\.ExportSpreadsheetFormatting$"
    "^pv\\.SaveStateAndScreenshot$"
    "^pvcrs\\.FindDataDialog$"
    "^pvcs\\.ColorOpacityTableEditorHistogram$"
    "^pvcs\\.SplitViewTrace$"

    # The generated paths are too long and don't work in MSVC.
    # See https://gitlab.kitware.com/paraview/paraview/-/issues/20589
    "^pv\\.TestDevelopmentInstall$"

    # This test has some weird rendering artifacts. It looks like the Intel
    # rendering bug, but our machines all use nVidia cards today.
    "^paraviewPython-TestColorHistogram$"

    # https://gitlab.kitware.com/paraview/paraview/-/issues/22801
    # There are warnings about initialization order confusion, but there are
    # then GL context errors. Not sure if these are related.
    "^paraviewPython-TestCatalystClient$"

    # Fails on windows.
    "pqWidgetsHeaderViewCheckState"

    # Fails sporadically (paraview/paraview#20702)
    "^pv\\.TestPythonConsole$"

    # Flaky with timeouts
    "^pvcs\\.UndoRedo1"

    # Fails on windows-vs2019-qt
    # See https://gitlab.kitware.com/paraview/paraview/-/issues/21771
    "\\.HelpWindowHistory$"

    # Flaky for some reasons
    # https://gitlab.kitware.com/paraview/paraview/-/issues/21421
    "\\.PythonEditorRun$"

    # Fails on windows-vs2022-qt
    # https://gitlab.kitware.com/paraview/paraview/-/merge_requests/7083
    "^pvcs\\.GroupDataSetOutputType$"
    "^pvcrs\\.GroupDataSetOutputType$"
    )
endif ()

if ("$ENV{CC}" STREQUAL "icx")
  list(APPEND test_exclusions
    # OpenMPI outputs text that ends up getting detected as a test failure.
    "^ParaViewExample-Catalyst2/CxxImageDataExample$"

    # Known-bad https://gitlab.kitware.com/paraview/paraview/-/issues/20108
    "^ParaViewExample-Catalyst$"

    # Shared memory limitations.
    "^Catalyst::WaveletMiniApp.package_test$"
    "^Catalyst::WaveletMiniApp.package_test_zip$"
    "^ParaView::RemotingServerManagerPython-TestGlobbing$"
    "^SurfaceLIC-OfficeContour-Batch$"
    "^SurfaceLIC-OfficeSlices-Batch$"
    )
endif ()

string(REPLACE ";" "|" test_exclusions "${test_exclusions}")
if (test_exclusions)
  set(test_exclusions "(${test_exclusions})")
endif ()

ctest_test(APPEND
  PARALLEL_LEVEL "${nproc}"
  TEST_LOAD "${nproc}"
  RETURN_VALUE test_result
  EXCLUDE "${test_exclusions}"
  OUTPUT_JUNIT "${CTEST_BINARY_DIRECTORY}/junit.xml"
  REPEAT UNTIL_PASS:3)
ctest_submit(PARTS Test)

include("${CMAKE_CURRENT_LIST_DIR}/ctest_annotation.cmake")
if (DEFINED build_id)
  ctest_annotation_report("${CTEST_BINARY_DIRECTORY}/annotations.json"
    "Build Summary" "https://open.cdash.org/build/${build_id}"
    "All Tests"     "https://open.cdash.org/viewTest.php?buildid=${build_id}"
    "Test Failures" "https://open.cdash.org/viewTest.php?onlyfailed&buildid=${build_id}"
    "Tests Not Run" "https://open.cdash.org/viewTest.php?onlynotrun&buildid=${build_id}"
    "Test Passes"   "https://open.cdash.org/viewTest.php?onlypassed&buildid=${build_id}"
  )
endif ()

if (test_result)
  message(FATAL_ERROR
    "Failed to test")
endif ()
