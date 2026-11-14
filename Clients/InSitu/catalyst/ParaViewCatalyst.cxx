// SPDX-FileCopyrightText: Copyright (c) Kitware Inc.
// SPDX-License-Identifier: BSD-3-Clause

#include <catalyst.h>
#include <catalyst_api.h>
#include <catalyst_conduit.hpp>
#include <catalyst_conduit_blueprint.hpp>
#include <catalyst_stub.h>

#include "vtkCatalystBlueprint.h"
#include "vtkConduitSource.h"
#include "vtkConvertToPartitionedDataSetCollection.h"
#include "vtkDataObjectToConduit.h"
#include "vtkDataObjectTree.h"
#include "vtkInSituInitializationHelper.h"
#include "vtkInSituPipelineIO.h"
#include "vtkInSituPipelinePython.h"
#include "vtkMultiProcessController.h"
#include "vtkPVLogger.h"
#include "vtkPartitionedDataSet.h"
#include "vtkPartitionedDataSetCollection.h"
#include "vtkSMPluginManager.h"
#include "vtkSMPropertyHelper.h"
#include "vtkSMProxyManager.h"
#include "vtkSMSessionProxyManager.h"
#include "vtkSMSourceProxy.h"
#include "vtkStringArray.h"
#include "vtkStringFormatter.h"
#include "vtkStringToken.h"

#include <exception>
#include <map>
#include <string>
#include <utility>
#include <vector>

#if VTK_MODULE_ENABLE_VTK_ParallelMPI
#include "vtkMPI.h"
#endif

#if VTK_MODULE_ENABLE_VTK_IOIOSS
#include "vtkIOSSReader.h"
#endif

#if VTK_MODULE_ENABLE_VTK_IOFides
#include "vtkFidesReader.h"
#endif

#if VTK_MODULE_ENABLE_VTK_vtkviskores
#include <viskores/cont/Initialize.h>
#endif

#if defined(_WIN32) && !defined(__MINGW32__)
const char SPLIT_PATH_CHAR = ';';
#else
const char SPLIT_PATH_CHAR = ':';
#endif

#include "catalyst_impl_paraview.h"

static bool update_producer_mesh_blueprint(const std::string& channel_name,
  const conduit_node* node, const conduit_node* global_fields, bool multimesh,
  const conduit_node* assemblyNode, bool multiblock, bool amr)
{
  auto producer = vtkInSituInitializationHelper::GetProducer(channel_name);
  if (producer == nullptr)
  {
    auto pxm = vtkSMProxyManager::GetProxyManager()->GetActiveSessionProxyManager();
    producer = vtkSMSourceProxy::SafeDownCast(pxm->NewProxy("sources", "Conduit"));
    if (!producer)
    {
      vtkLogF(ERROR, "Failed to create 'Conduit' proxy!");
      return false;
    }
    vtkInSituInitializationHelper::SetProducer(channel_name, producer);
    producer->Delete();
  }

  auto algo = vtkConduitSource::SafeDownCast(producer->GetClientSideObject());
  algo->SetNode(node);
  algo->SetGlobalFieldsNode(global_fields);
  algo->SetUseMultiMeshProtocol(multimesh);
  algo->SetOutputMultiBlock(multiblock);
  algo->SetAssemblyNode(assemblyNode);
  algo->SetUseAMRMeshProtocol(amr);
  vtkInSituInitializationHelper::MarkProducerModified(channel_name);
  return true;
}

static vtkSmartPointer<vtkInSituPipeline> create_precompiled_pipeline(const conduit_cpp::Node& node)
{
  if (node["type"].as_string() == "io")
  {
    vtkNew<vtkInSituPipelineIO> pipeline;
    pipeline->SetFileName(node["filename"].as_string().c_str());
    pipeline->SetChannelName(node["channel"].as_string().c_str());
    return pipeline;
  }
  else
  {
    return nullptr;
  }
}

static bool update_producer_ioss(const std::string& channel_name, const conduit_cpp::Node* node,
  const conduit_cpp::Node* vtkNotUsed(global_fields))
{
#if VTK_MODULE_ENABLE_VTK_IOIOSS
  auto producer = vtkInSituInitializationHelper::GetProducer(channel_name);
  if (producer == nullptr)
  {
    auto pxm = vtkSMProxyManager::GetProxyManager()->GetActiveSessionProxyManager();
    producer = vtkSMSourceProxy::SafeDownCast(pxm->NewProxy("sources", "IOSSReader"));
    if (!producer)
    {
      vtkLogF(ERROR, "Failed to create 'Conduit' proxy!");
      return false;
    }
    vtkSMPropertyHelper(producer, "FileName").Set("catalyst.bin");
    producer->UpdateVTKObjects();
    vtkInSituInitializationHelper::SetProducer(channel_name, producer);
    producer->Delete();
  }

  auto algo = vtkIOSSReader::SafeDownCast(producer->GetClientSideObject());
  algo->SetDatabaseTypeOverride("catalyst");
  // The memory address of the conduit node may or may not change over time. So we need to always
  // set the property. To accomplish that, we first remove the property and then add it back.
  algo->RemoveProperty("CATALYST_CONDUIT_NODE");
  algo->AddProperty(
    "CATALYST_CONDUIT_NODE", conduit_cpp::c_node(const_cast<conduit_cpp::Node*>(node)));
  /*
  algo->SetGlobalFieldsNode(global_fields);
  */
  vtkInSituInitializationHelper::MarkProducerModified(channel_name);
  return true;
#else
  (void)channel_name;
  (void)node;
  return false;
#endif
}

static bool update_producer_fides(
  const std::string& channel_name, const conduit_cpp::Node& node, double& time)
{
#if VTK_MODULE_ENABLE_VTK_IOFides
  auto producer = vtkInSituInitializationHelper::GetProducer(channel_name);
  if (producer == nullptr)
  {
    auto pxm = vtkSMProxyManager::GetProxyManager()->GetActiveSessionProxyManager();
    producer = vtkSMSourceProxy::SafeDownCast(pxm->NewProxy("sources", "FidesJSONReader"));
    if (!producer)
    {
      vtkLogF(ERROR, "Failed to create 'Fides' proxy!");
      return false;
    }

    vtkSMPropertyHelper(producer, "FileName").Set(node["json_file"].as_string().c_str());
    vtkSMPropertyHelper(producer, "DataSourceIO")
      .Set(0, node["data_source_io/source"].as_string().c_str());
    vtkSMPropertyHelper(producer, "DataSourceIO")
      .Set(1, node["data_source_io/address"].as_string().c_str());
    vtkSMPropertyHelper(producer, "DataSourcePath")
      .Set(0, node["data_source_path/source"].as_string().c_str());
    vtkSMPropertyHelper(producer, "DataSourcePath")
      .Set(1, node["data_source_path/path"].as_string().c_str());
    vtkInSituInitializationHelper::SetProducer(channel_name, producer);
    producer->UpdateVTKObjects();
    // Required so that vtkFidesReader will setup the inline reader
    producer->UpdatePipelineInformation();
    producer->Delete();
  }
  auto algo = vtkFidesReader::SafeDownCast(producer->GetClientSideObject());
  algo->PrepareNextStep();
  time = algo->GetTimeOfCurrentStep();
  vtkInSituInitializationHelper::MarkProducerModified(channel_name);
  return true;
#else
  (void)channel_name;
  (void)time;
  return false;
#endif
}

// Wire a "fides_conduit" channel: a per-channel Fides JSON schema (either a
// path via channel_node["schema_file"] or an inline string via
// channel_node["schema"]) together with a live conduit::Node tree handed to
// Fides as the single data source. The conduit tree itself lives at
// channel_node["data"] (same convention as the other channel types).
//
// Unlike "fides", there is no ADIOS step / SST stream involved: the producer
// reads directly from the in-memory conduit tree each time the simulation
// triggers a Catalyst execute. channel_time is forwarded to the reader so
// the output's DATA_TIME_STEP is set and downstream extractors (notably the
// Fides writer) can persist the per-step time alongside the data.
static bool update_producer_fides_conduit(
  const std::string& channel_name, const conduit_cpp::Node& channel_node, double channel_time)
{
#if VTK_MODULE_ENABLE_VTK_IOFides
  auto producer = vtkInSituInitializationHelper::GetProducer(channel_name);
  if (producer == nullptr)
  {
    auto pxm = vtkSMProxyManager::GetProxyManager()->GetActiveSessionProxyManager();
    producer = vtkSMSourceProxy::SafeDownCast(pxm->NewProxy("sources", "FidesJSONReader"));
    if (!producer)
    {
      vtkLogF(
        ERROR, "Failed to create 'FidesJSONReader' proxy for channel '%s'!", channel_name.c_str());
      return false;
    }
    vtkInSituInitializationHelper::SetProducer(channel_name, producer);
    producer->Delete();
  }

  // Configure the reader directly via the algorithm: the proxy property
  // surface only carries SetFileName for the schema, but we also need to
  // accept an inline JSON string and to bind a conduit::Node by pointer.
  auto algo = vtkFidesReader::SafeDownCast(producer->GetClientSideObject());
  if (!algo)
  {
    vtkLogF(ERROR, "Producer on channel '%s' is not a vtkFidesReader.", channel_name.c_str());
    return false;
  }

  if (channel_node.has_path("schema_file"))
  {
    algo->SetFileName(channel_node["schema_file"].as_string());
  }
  else if (channel_node.has_path("schema"))
  {
    algo->SetSchema(channel_node["schema"].as_string());
  }
  else
  {
    vtkLogF(ERROR, "channel '%s' (type=fides_conduit) requires either 'schema_file' or 'schema'.",
      channel_name.c_str());
    return false;
  }

  // Parse the model now so we can discover the data source name. We require
  // the schema to declare exactly one data source; the user does not pass a
  // source name explicitly.
  algo->ParseDataModel();
  auto* names = algo->GetDataSourceNames();
  if (!names || names->GetNumberOfValues() != 1)
  {
    vtkLogF(ERROR,
      "channel '%s' (type=fides_conduit): the data model must declare exactly one data "
      "source, found %d.",
      channel_name.c_str(), names ? static_cast<int>(names->GetNumberOfValues()) : 0);
    return false;
  }
  const std::string source_name = names->GetValue(0);

  // Bind the channel's data node as the (single) source. The node is
  // re-bound every step because the conduit node memory address can move
  // between Catalyst executes; SetDataSourceNode replaces any prior binding
  // for this source name. The reader does not take ownership of the memory,
  // so the conduit tree must stay valid until the pipeline update completes
  // -- it does, since the caller owns it for the duration of this execute.
  const auto data_node = channel_node["data"];
  conduit_node* c_data = conduit_cpp::c_node(const_cast<conduit_cpp::Node*>(&data_node));
  if (!algo->SetDataSourceNode(source_name, c_data))
  {
    vtkLogF(ERROR, "channel '%s' (type=fides_conduit): failed to bind conduit data source '%s'.",
      channel_name.c_str(), source_name.c_str());
    return false;
  }

  // Forward the channel's current time to the reader so the output's
  // DATA_TIME_STEP is set; VTK propagates that key downstream and the
  // Fides writer will pick it up via vtkDataObject::DATA_TIME_STEP().
  algo->SetTimeValue(channel_time);

  vtkInSituInitializationHelper::MarkProducerModified(channel_name);
  return true;
#else
  (void)channel_name;
  (void)channel_node;
  (void)channel_time;
  return false;
#endif
}

static bool process_script_args(vtkInSituPipelinePython* pipeline, const conduit_cpp::Node& node)
{
  std::vector<std::string> args;
  conduit_index_t nchildren = node.number_of_children();
  args.reserve(nchildren);
  for (conduit_index_t i = 0; i < nchildren; ++i)
  {
    args.push_back(node.child(i).as_string());
  }
  pipeline->SetArguments(args);
  return true;
}

/**
 * Fill a conduit node's channel with a specified name with the dataset given by the proxy's
 * ClientSideObject. Return true if the mesh conversion to conduit was successful if it happened,
 * even if the channel is empty.
 */
static bool convert_to_blueprint_mesh(
  vtkSMProxy* proxy, const std::string& name, conduit_cpp::Node& node)
{
  if (proxy == nullptr)
  {
    return true;
  }

  auto sourceDataset = vtkAlgorithm::SafeDownCast(proxy->GetClientSideObject());
  if (sourceDataset == nullptr)
  {
    return true;
  }

  sourceDataset->Update();
  vtkDataObject* outputDataObject = sourceDataset->GetOutputDataObject(0);
  if (outputDataObject == nullptr)
  {
    return true;
  }

  if (auto object_tree = vtkDataObjectTree::SafeDownCast(outputDataObject))
  {
    conduit_cpp::Node channel = node[name];
    channel["type"] = "multimesh";

    vtkNew<vtkConvertToPartitionedDataSetCollection> convertToPDC;
    convertToPDC->SetInputDataObject(object_tree);
    convertToPDC->Update();

    vtkPartitionedDataSetCollection* pdc = convertToPDC->GetOutput();
    conduit_cpp::Node channel_data = node[name]["data"];
    bool res = vtkDataObjectToConduit::FillConduitNode(pdc, channel_data);
    vtkDataObjectToConduit::FillConduitNodeAssembly(pdc, channel);
    return res;
  }

  node[name]["type"] = "mesh";
  conduit_cpp::Node channel_data = node[name]["data"];
  return vtkDataObjectToConduit::FillConduitNode(outputDataObject, channel_data);
}

enum paraview_catalyst_status
{
  paraview_catalyst_status_invalid_node = 100,
  paraview_catalyst_status_results = 101,
  paraview_catalyst_status_pipeline_execute_failed = 102,
  paraview_catalyst_status_exception = 103,
  paraview_catalyst_status_pipeline_finalize_failed = 104,
};
#define pvcatalyst_err(name) static_cast<enum catalyst_status>(paraview_catalyst_status_##name)

namespace
{
// Exceptions must not cross the C interface, so each entry point reports one as an error.
template <typename Call>
enum catalyst_status catch_exceptions(const char* function, Call&& call)
{
  try
  {
    return call();
  }
  catch (const std::exception& e)
  {
    vtkLogF(ERROR, "'%s' threw: %s", function, e.what());
  }
  catch (...)
  {
    vtkLogF(ERROR, "'%s' threw an unknown exception", function);
  }
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  return pvcatalyst_err(exception);
}
}

//-----------------------------------------------------------------------------
static enum catalyst_status initialize_paraview(const conduit_node* params)
{
  vtkLogger::Init();
  vtkVLogScopeFunction(PARAVIEW_LOG_CATALYST_VERBOSITY());

  const conduit_cpp::Node cpp_params = conduit_cpp::cpp_node(const_cast<conduit_node*>(params));
  if (!cpp_params.has_path("catalyst"))
  {
    // no catalyst params specified, right now, am not sure if this is a error.
    vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
      "'catalyst' node node present. using default initialization params.");
  }
  else if (!vtkCatalystBlueprint::Verify("initialize", cpp_params["catalyst"]))
  {
    vtkLogF(
      ERROR, "invalid 'catalyst' node passed to 'catalyst_initialize'. Initialization failed.");
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    return pvcatalyst_err(invalid_node);
  }

#if VTK_MODULE_ENABLE_VTK_ParallelMPI
  static_assert(sizeof(MPI_Fint) <= sizeof(vtkTypeUInt64),
    "MPI_Fint size is greater than 64bit! That is not supported.");
  vtkTypeUInt64 comm = 0;
  int isMPIInitialized = 0;
  if (MPI_Initialized(&isMPIInitialized) == MPI_SUCCESS && isMPIInitialized)
  {
    comm = static_cast<vtkTypeUInt64>(MPI_Comm_c2f(MPI_COMM_WORLD));
    if (cpp_params.has_path("catalyst/mpi_comm"))
    {
      comm = cpp_params["catalyst/mpi_comm"].to_int64();
    }
  }
#else
  const vtkTypeUInt64 comm = 0;
#endif
  std::vector<std::string> python_paths;
  if (cpp_params.has_path("catalyst/python_path"))
  {
    std::string pythonPath = cpp_params["catalyst/python_path"].as_string();
    python_paths = vtksys::SystemTools::SplitString(pythonPath, SPLIT_PATH_CHAR);
  }
  vtkInSituInitializationHelper::Initialize(comm, python_paths);

  // Async Catalyst passes the function that holds the simulation, as it passes the
  // communicator.
  void (*setSyncPoint)(long long) = nullptr;
  if (cpp_params.has_path("catalyst/async/set_sync_point"))
  {
    const auto address = cpp_params["catalyst/async/set_sync_point"].to_int64();
    // NOLINTNEXTLINE(performance-no-int-to-ptr): the address arrives as an int64 parameter
    setSyncPoint = reinterpret_cast<void (*)(long long)>(address);
  }
  vtkInSituPipelinePython::SetCatalystSyncPointFunction(setSyncPoint);

  if (cpp_params.has_path("catalyst/scripts"))
  {
    if (vtkInSituInitializationHelper::IsPythonSupported())
    {
      auto& scripts = cpp_params["catalyst/scripts"];
      conduit_index_t nchildren = scripts.number_of_children();
      for (conduit_index_t i = 0; i < nchildren; ++i)
      {
        auto script = scripts.child(i);
        const auto fname =
          script.dtype().is_string() ? script.as_string() : script["filename"].as_string();

        vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(), "Analysis script: '%s'", fname.c_str());

        auto pipeline = vtkInSituInitializationHelper::AddPipeline(script.name(), fname);

        // check for optional 'args'
        if (script.has_path("args") && pipeline)
        {
          ::process_script_args(vtkInSituPipelinePython::SafeDownCast(pipeline), script["args"]);
        }
      }
    }
    else
    {
      vtkLogF(WARNING, "Python support not enabled, 'catalyst/scripts' are ignored.");
    }
  }

  if (cpp_params.has_path("catalyst/proxies"))
  {
    auto plmgr = vtkSMProxyManager::GetProxyManager()->GetPluginManager();

    const auto& proxies = cpp_params["catalyst/proxies"];
    conduit_index_t nchildren = proxies.number_of_children();
    for (conduit_index_t i = 0; i < nchildren; ++i)
    {
      auto proxy = proxies.child(i);
      const auto proxyFilename =
        proxy.dtype().is_string() ? proxy.as_string() : proxy["filename"].as_string();

      if (!plmgr->LoadLocalPlugin(proxyFilename.c_str()))
      {
        vtkLog(ERROR, "Failed to load plugin xml " << proxyFilename);
      }
      else
      {
        vtkLog(INFO, "Catalyst plugin loaded: " << proxyFilename);
      }
    }
  }

  if (cpp_params.has_path("catalyst/pipelines"))
  {
    auto& pipelines = cpp_params["catalyst/pipelines"];
    conduit_index_t nchildren = pipelines.number_of_children();
    for (conduit_index_t i = 0; i < nchildren; ++i)
    {
      if (auto p = create_precompiled_pipeline(pipelines.child(i)))
      {
        p->SetName(pipelines.child(i).name().c_str());
        vtkInSituInitializationHelper::AddPipeline(p);
      }
    }
  }

  if (!cpp_params.has_path("catalyst/scripts") && !cpp_params.has_path("catalyst/pipelines"))
  {
    // no catalyst initialization specified.
    vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
      "No Catalyst Python scripts or pre-compiled pipelines specified. No "
      "analysis pipelines will be executed.");
  }

#if VTK_MODULE_ENABLE_VTK_vtkviskores
  {
    static bool viskoresInitialized = false;

    if (!viskoresInitialized)
    {
      if (cpp_params.has_path("catalyst/viskores/args"))
      {
        const auto& argsNode = cpp_params["catalyst/viskores/args"];

        std::vector<std::string> args;

        // argv[0] must exist (dummy program name)
        args.emplace_back("catalyst");

        for (conduit_index_t i = 0; i < argsNode.number_of_children(); ++i)
        {
          args.emplace_back(argsNode.child(i).as_string());
        }

        std::vector<char*> argv;
        argv.reserve(args.size() + 1);

        for (auto& s : args)
        {
          argv.push_back(const_cast<char*>(s.c_str()));
        }

        argv.push_back(nullptr);

        int argc = static_cast<int>(args.size());

        vtkVLogF(
          PARAVIEW_LOG_CATALYST_VERBOSITY(), "Initializing viskores with %d arguments", argc);

        viskores::cont::Initialize(argc, argv.data());

        viskoresInitialized = true;
      }
    }
  }
#endif

  return catalyst_status_ok;
}

//-----------------------------------------------------------------------------
// Whether every rank passed the same channels. Their producers run collectives, so a rank without
// data for a channel or mesh must pass an empty node. A rank that cannot compare its channels
// passes invalidNode, so that every rank fails.
static const std::map<std::string, std::string> invalidNode = { { "", "" } };
static bool parallel()
{
  auto controller = vtkMultiProcessController::GetGlobalController();
  return controller && controller->GetNumberOfProcesses() > 1;
}

static bool same_channels_on_all_ranks(const std::map<std::string, std::string>& structures)
{
  if (!::parallel())
  {
    return true;
  }
  auto controller = vtkMultiProcessController::GetGlobalController();
  std::string channels;
  for (const auto& [name, structure] : structures)
  {
    channels += name + '\n' + structure;
  }
  const vtkTypeInt64 hash = vtkStringToken::StringHash(channels.data(), channels.size());
  const vtkTypeInt64 local[2] = { hash, -hash };
  vtkTypeInt64 minimum[2];
  controller->AllReduce(local, minimum, 2, vtkCommunicator::MIN_OP);
  return minimum[0] == -minimum[1];
}

namespace
{
//-----------------------------------------------------------------------------
// Takes part in the comparison of the channels when execute_paraview leaves before it, by an early
// return or an exception, so that the other ranks do not wait for this one.
struct ChannelsComparison
{
  bool Done = false;
  ~ChannelsComparison()
  {
    if (!this->Done)
    {
      ::same_channels_on_all_ranks(invalidNode);
    }
  }
};

//-----------------------------------------------------------------------------
// The mesh names of each multimesh channel at the last execute. Conduit finds a child's name by
// searching its parent, so they are checked by lookup before being read again.
std::map<std::string, std::vector<std::string>> lastMeshNames;

const std::vector<std::string>& mesh_names(
  const std::string& channel, const conduit_cpp::Node& data)
{
  auto& names = lastMeshNames[channel];
  const conduit_index_t count = data.number_of_children();
  bool same = static_cast<std::size_t>(count) == names.size();
  conduit_node* node = conduit_cpp::c_node(&data);
  for (conduit_index_t i = 0; same && i < count; ++i)
  {
    same = data.has_child(names[i]) &&
      conduit_node_child(node, i) == conduit_node_child_by_name(node, names[i].c_str());
  }
  if (!same)
  {
    names.clear();
    names.reserve(count);
    for (conduit_index_t i = 0; i < count; ++i)
    {
      names.push_back(data.child(i).name());
    }
  }
  return names;
}
}

//-----------------------------------------------------------------------------
static enum catalyst_status execute_paraview(const conduit_node* params)
{
  vtkVLogScopeFunction(PARAVIEW_LOG_CATALYST_VERBOSITY());
  ChannelsComparison comparison;

  const conduit_cpp::Node cpp_params = conduit_cpp::cpp_node(const_cast<conduit_node*>(params));
  if (!cpp_params.has_path("catalyst"))
  {
    vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(), "Path 'catalyst' is not provided. Skipping.");
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    return pvcatalyst_err(invalid_node);
  }

  const auto& root = cpp_params["catalyst"];
  if (!vtkCatalystBlueprint::Verify("execute", root))
  {
    vtkLogF(ERROR, "invalid 'catalyst' node passed to 'catalyst_execute'. Execution failed.");
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    return pvcatalyst_err(invalid_node);
  }

  // Dynamic pipeline registration via 'state/pipelines'.
  //
  // Each child of 'state/pipelines' may be either:
  //   - a string: name of an already-registered pipeline to execute, or
  //   - an object describing a pipeline to register on-the-fly (if not
  //     already known) and then execute.
  //
  // The object form is dispatched on the 'type' field (default "script"):
  //   - "script": Python script pipeline, schema {name, filename, [args]}
  //               where filename is the path to the .py script.
  //               Requires Python support.
  //   - "io":     C++ pre-compiled file-writer pipeline, schema
  //               {name, type, filename, channel} where filename is the
  //               output path and channel selects which mesh to write.
  //               The actual writer is chosen by extension via
  //               vtkSMWriterFactory (XML VTK formats, legacy VTK, CGNS,
  //               Exodus, IOSS, image formats, etc.).
  //
  // String-form children are passed through unchanged and selected for
  // execution later in vtkInSituInitializationHelper::ExecutePipelines.
  //
  // Schema and type guarantees: vtkCatalystBlueprint::Verify("execute",
  // root) above has already validated the per-type field shapes (string
  // 'name', string 'type' if present, string 'filename', string 'args'
  // children, string 'channel'). The .as_string() calls below are safe
  // by construction; we do not re-check types here.
  //
  // Name is identity: an object-form entry referencing an
  // already-registered name is treated as selection only. If its
  // distinguishing fields (filename or args for scripts; filename or
  // channel for io) differ from what was registered, the user is warned
  // and the existing registration is retained. To use different values,
  // register under a new name.
  if (root.has_path("state/pipelines"))
  {
    const auto state_pipelines = root["state/pipelines"];
    const conduit_index_t nchildren = state_pipelines.number_of_children();
    for (conduit_index_t i = 0; i < nchildren; ++i)
    {
      const auto entry = state_pipelines.child(i);
      if (!entry.dtype().is_object())
      {
        // String-form entry: handled later as a selection-only name
        // by vtkInSituInitializationHelper::ExecutePipelines.
        continue;
      }
      const std::string name = entry["name"].as_string();
      const std::string type = entry.has_child("type") ? entry["type"].as_string() : "script";

      auto* existing = vtkInSituInitializationHelper::GetPipeline(name);
      if (existing != nullptr)
      {
        // Name already registered. Warn on mismatches against the
        // appropriate fields for this entry's type.
        if (type == "script")
        {
          auto* existingPy = vtkInSituPipelinePython::SafeDownCast(existing);
          const std::string fname = entry["filename"].as_string();
          if (existingPy != nullptr && existingPy->GetFileName() != nullptr &&
            fname != existingPy->GetFileName())
          {
            vtkLogF(WARNING,
              "dynamic 'state/pipelines' entry '%s' (type=script) references an "
              "already-registered pipeline with a different filename. Existing "
              "registration is retained; the new filename '%s' and any new args "
              "are ignored. To use different values, register under a new name.",
              name.c_str(), fname.c_str());
          }
          else if (existingPy != nullptr && entry.has_path("args"))
          {
            // Compare args against existing without allocating: bail on
            // length mismatch or first per-element difference.
            const auto args_node = entry["args"];
            const conduit_index_t nargs = args_node.number_of_children();
            const auto& existing_args = existingPy->GetArguments();
            bool args_differ = (static_cast<size_t>(nargs) != existing_args.size());
            for (conduit_index_t a = 0; !args_differ && a < nargs; ++a)
            {
              if (args_node.child(a).as_string() != existing_args[a])
              {
                args_differ = true;
              }
            }
            if (args_differ)
            {
              vtkLogF(WARNING,
                "dynamic 'state/pipelines' entry '%s' (type=script) references an "
                "already-registered pipeline with different args. Existing args "
                "are retained; the new args are ignored. To use different args, "
                "register under a new name.",
                name.c_str());
            }
          }
        }
        else if (type == "io")
        {
          auto* existingIO = vtkInSituPipelineIO::SafeDownCast(existing);
          const std::string fname = entry["filename"].as_string();
          const std::string channel = entry["channel"].as_string();
          if (existingIO != nullptr && existingIO->GetFileName() != nullptr &&
            fname != existingIO->GetFileName())
          {
            vtkLogF(WARNING,
              "dynamic 'state/pipelines' entry '%s' (type=io) references an "
              "already-registered pipeline with a different output filename. "
              "Existing registration is retained; the new filename '%s' is "
              "ignored. To use different values, register under a new name.",
              name.c_str(), fname.c_str());
          }
          else if (existingIO != nullptr && existingIO->GetChannelName() != nullptr &&
            channel != existingIO->GetChannelName())
          {
            vtkLogF(WARNING,
              "dynamic 'state/pipelines' entry '%s' (type=io) references an "
              "already-registered pipeline with a different channel. Existing "
              "registration is retained; the new channel '%s' is ignored. "
              "To use different values, register under a new name.",
              name.c_str(), channel.c_str());
          }
        }
        continue; // already registered: selection only
      }

      if (type == "script")
      {
        if (!vtkInSituInitializationHelper::IsPythonSupported())
        {
          vtkLogF(WARNING,
            "Python support not enabled, dynamic 'state/pipelines' entry '%s' "
            "(type=script) is ignored.",
            name.c_str());
          continue;
        }
        const std::string fname = entry["filename"].as_string();
        vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
          "Dynamically registering analysis script: '%s' (name='%s')", fname.c_str(), name.c_str());
        auto* pipeline = vtkInSituInitializationHelper::AddPipeline(name, fname);
        if (pipeline && entry.has_path("args"))
        {
          ::process_script_args(vtkInSituPipelinePython::SafeDownCast(pipeline), entry["args"]);
        }
      }
      else if (type == "io")
      {
        vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
          "Dynamically registering C++ IO pipeline (name='%s', filename='%s', channel='%s')",
          name.c_str(), entry["filename"].as_string().c_str(),
          entry["channel"].as_string().c_str());
        auto pipeline = ::create_precompiled_pipeline(entry);
        if (pipeline)
        {
          pipeline->SetName(name.c_str());
          vtkInSituInitializationHelper::AddPipeline(pipeline);
        }
      }
      // Unknown types were rejected by the verifier above.
    }
  }

  // catalyst/timestep or catalyst/cycle is used to indicate the timestep
  // catalyst/time is used to provide the time
  const int timestep = root.has_path("state/timestep")
    ? root["state/timestep"].to_int64()
    : (root.has_path("state/cycle") ? root["state/cycle"].to_int64() : 0);
  double time = root.has_path("state/time") ? root["state/time"].to_float64() : 0;

  const int output_multiblock =
    root.has_path("state/multiblock") ? root["state/multiblock"].to_int() : 0;

  vtkVLogScopeF(
    PARAVIEW_LOG_CATALYST_VERBOSITY(), "co-processing for timestep=%d, time=%f", timestep, time);

  conduit_cpp::Node globalFields;
  const bool compareChannels = ::parallel();
  std::map<std::string, std::string> structures;
  struct Channel
  {
    conduit_index_t Index;
    std::string Name;
    std::string Type;
    int Timestep;
    double Time;
    int Multiblock;
  };
  std::vector<Channel> validChannels;

  // catalyst/channels are used to communicate meshes.
  if (root.has_child("channels"))
  {
    const auto channels = root["channels"];
    const conduit_index_t nchildren = channels.number_of_children();
    for (conduit_index_t i = 0; i < nchildren; ++i)
    {
      const auto channel_node = channels.child(i);
      const std::string channel_name = channel_node.name();
      const std::string type = channel_node["type"].as_string();

      const auto data_node = channel_node["data"];
      bool is_valid = true;

      // check for optional channel state data
      const int channel_timestep = channel_node.has_path("state/timestep")
        ? channel_node["state/timestep"].to_int64()
        : (channel_node.has_path("state/cycle") ? channel_node["state/cycle"].to_int64()
                                                : timestep);

      const double channel_time =
        channel_node.has_path("state/time") ? channel_node["state/time"].to_float64() : time;

      const int channel_output_multiblock = channel_node.has_path("state/multiblock")
        ? channel_node["state/multiblock"].to_int()
        : output_multiblock;

      if (type == "mesh")
      {
        conduit_cpp::Node info;
        is_valid = conduit_cpp::Blueprint::verify("mesh", data_node, info);
        if (!is_valid)
        {
          vtkLogF(ERROR, "'data' on channel '%s' is not a valid 'mesh'; skipping channel.",
            channel_name.c_str());
        }
      }
      else if (type == "multimesh")
      {
        for (conduit_index_t didx = 0, dmax = data_node.number_of_children();
             didx < dmax && is_valid; ++didx)
        {
          const auto mesh_node = data_node.child(didx);
          conduit_cpp::Node info;
          is_valid = conduit_cpp::Blueprint::verify("mesh", mesh_node, info);
          if (!is_valid)
          {
            vtkLogF(ERROR, "'data/%s' on channel '%s' is not a valid 'mesh'; skipping channel.",
              mesh_node.name().c_str(), channel_name.c_str());
          }
        }

        if (channel_node.has_path("assembly"))
        {
          is_valid = vtkCatalystBlueprint::Verify("assembly", channel_node["assembly"]);
          if (!is_valid)
          {
            vtkLogF(ERROR, "'assembly' on channel '%s' is not valid; skipping channel.",
              channel_name.c_str());
          }
        }
      }
      else if (type == "ioss")
      {
#if VTK_MODULE_ENABLE_VTK_IOIOSS
        is_valid = true;
        vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
          "IOSS mesh detected for channel (%s); validation will be skipped for now",
          channel_name.c_str());
#else
        is_valid = false;
        vtkLogF(ERROR, "IOSS mesh is not supported by this build. Rebuild with IOSS enabled.");
#endif
      }
      else if (type == "fides")
      {
#if VTK_MODULE_ENABLE_VTK_IOFides
        is_valid = true;
        vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
          "Fides mesh detected for channel (%s); validation will be skipped for now",
          channel_name.c_str());
#else
        is_valid = false;
        vtkLogF(ERROR, "Fides mesh is not supported by this build. Rebuild with Fides enabled.");
#endif
      }
      else if (type == "fides_conduit")
      {
#if VTK_MODULE_ENABLE_VTK_IOFides
        is_valid = true;
        vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
          "Fides-via-conduit mesh detected for channel (%s); validation will be skipped for now",
          channel_name.c_str());
#else
        is_valid = false;
        vtkLogF(
          ERROR, "fides_conduit mesh is not supported by this build. Rebuild with Fides enabled.");
#endif
      }
      else if (type == "amrmesh")
      {
        is_valid = true;
        vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
          "amrmesh mesh detected for channel (%s); validation will be skipped for now",
          channel_name.c_str());
      }
      else
      {
        is_valid = false;
        vtkLogF(ERROR, "channel '%s' has unsupported type '%s'; skipping.", channel_name.c_str(),
          type.c_str());
      }

      std::string& structure = structures[channel_name];
      if (!is_valid)
      {
        structure = "invalid\n";
        continue; // skip this channel.
      }
      structure = type + '\n';
      if (compareChannels && (type == "mesh" || type == "multimesh" || type == "amrmesh"))
      {
        structure += vtk::to_string(channel_output_multiblock) + '\n';
        if (type == "multimesh")
        {
          for (const auto& mesh : ::mesh_names(channel_name, data_node))
          {
            structure += mesh + '\n';
          }
        }
        if (channel_node.has_path("assembly"))
        {
          structure += channel_node["assembly"].to_json() + '\n';
        }
      }
      validChannels.push_back(
        { i, channel_name, type, channel_timestep, channel_time, channel_output_multiblock });
    }
  }
  else
  {
    vtkVLogF(PARAVIEW_LOG_CATALYST_VERBOSITY(),
      "No 'catalyst/channels' found. No meshes will be processed.");
  }

  comparison.Done = true;
  if (!::same_channels_on_all_ranks(structures))
  {
    vtkLogF(ERROR,
      "ranks pass different channels; every rank must pass every channel and mesh, with an empty "
      "node where it has no data.");
    return pvcatalyst_err(invalid_node);
  }

  if (!validChannels.empty())
  {
    const auto channels = root["channels"];
    for (const auto& [i, channel_name, type, channel_timestep, channel_time,
           channel_output_multiblock] : validChannels)
    {
      const auto channel_node = channels.child(i);
      const auto data_node = channel_node["data"];

      // populate field data node for this channel.
      auto fields = globalFields[channel_name];
      fields["time"].set(channel_time);
      fields["timestep"].set(channel_timestep);
      fields["cycle"].set(channel_timestep);
      fields["channel"].set(channel_name);
      if (type == "mesh" || type == "multimesh" || type == "amrmesh")
      {
        conduit_node* assembly = nullptr;
        if (channel_node.has_path("assembly"))
        {
          auto anode = channel_node["assembly"];
          assembly = conduit_cpp::c_node(&anode);
        }
        update_producer_mesh_blueprint(channel_name, conduit_cpp::c_node(&data_node),
          conduit_cpp::c_node(&fields), type == "multimesh", assembly,
          channel_output_multiblock != 0, type == "amrmesh");
      }
      else if (type == "ioss")
      {
        update_producer_ioss(channel_name, &data_node, &fields);
      }
      else if (type == "fides")
      {
        update_producer_fides(channel_name, cpp_params["catalyst/fides"], time);
      }
      else if (type == "fides_conduit")
      {
        update_producer_fides_conduit(channel_name, channel_node, channel_time);
      }

      // Set in situ mode. Temporal filters are notified that they don't have the whole time
      // series up front
      auto producer = vtkInSituInitializationHelper::GetProducer(channel_name);
      if (auto algo = vtkAlgorithm::SafeDownCast(producer->GetClientSideObject()))
      {
        algo->SetNoPriorTemporalAccessInformationKey();
      }
    }
  }

  if (!vtkInSituInitializationHelper::ExecutePipelines(params))
  {
    vtkLogF(ERROR, "catalyst pipeline failed to execute");
    return pvcatalyst_err(pipeline_execute_failed);
  }

  return catalyst_status_ok;
}

//-----------------------------------------------------------------------------
static enum catalyst_status finalize_paraview(const conduit_node* params)
{
  vtkVLogScopeFunction(PARAVIEW_LOG_CATALYST_VERBOSITY());

  const conduit_cpp::Node cpp_params = conduit_cpp::cpp_node(const_cast<conduit_node*>(params));
  if (cpp_params.has_path("catalyst") &&
    !vtkCatalystBlueprint::Verify("finalize", cpp_params["catalyst"]))
  {
    vtkLogF(ERROR, "invalid 'catalyst' node passed to 'catalyst_finalize'. Finalization may fail.");
  }

  vtkInSituPipelinePython::SetCatalystSyncPointFunction(nullptr);
  const bool finalized = vtkInSituInitializationHelper::Finalize();
  ::lastMeshNames.clear();
  if (!finalized)
  {
    vtkLogF(ERROR, "catalyst pipeline failed to finalize");
    return pvcatalyst_err(pipeline_finalize_failed);
  }

  return catalyst_status_ok;
}

//-----------------------------------------------------------------------------
static enum catalyst_status about_paraview(conduit_node* params)
{
  catalyst_stub_about(params);
  conduit_cpp::Node cpp_params = conduit_cpp::cpp_node(params);
  cpp_params["catalyst"]["capabilities"].append().set("paraview");
  if (vtkInSituInitializationHelper::IsPythonSupported())
  {
    cpp_params["catalyst"]["capabilities"].append().set("python");
  }
  cpp_params["catalyst"]["implementation"] = "paraview";

  return catalyst_status_ok;
}

//-----------------------------------------------------------------------------
static enum catalyst_status results_paraview(conduit_node* params)
{
  auto stub_error_status = catalyst_stub_results(params);

  if (stub_error_status != catalyst_status_ok)
  {
    return stub_error_status;
  }

  conduit_cpp::Node cpp_params = conduit_cpp::cpp_node(params);
  auto catalyst_node = cpp_params["catalyst"];

  bool is_success = true;
  std::vector<std::pair<std::string, vtkSMProxy*>> steerableProxies;
  vtkInSituInitializationHelper::GetSteerableProxies(steerableProxies);
  for (auto& proxy : steerableProxies)
  {
    is_success &= convert_to_blueprint_mesh(proxy.second, proxy.first, catalyst_node);
  }

  vtkInSituInitializationHelper::GetResultsFromPipelines(params);

  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  return is_success ? catalyst_status_ok : pvcatalyst_err(results);
}

//-----------------------------------------------------------------------------
enum catalyst_status catalyst_initialize_paraview(const conduit_node* params)
{
  return catch_exceptions("catalyst_initialize", [&] { return initialize_paraview(params); });
}

//-----------------------------------------------------------------------------
enum catalyst_status catalyst_execute_paraview(const conduit_node* params)
{
  return catch_exceptions("catalyst_execute", [&] { return execute_paraview(params); });
}

//-----------------------------------------------------------------------------
enum catalyst_status catalyst_finalize_paraview(const conduit_node* params)
{
  return catch_exceptions("catalyst_finalize", [&] { return finalize_paraview(params); });
}

//-----------------------------------------------------------------------------
enum catalyst_status catalyst_about_paraview(conduit_node* params)
{
  return catch_exceptions("catalyst_about", [&] { return about_paraview(params); });
}

//-----------------------------------------------------------------------------
enum catalyst_status catalyst_results_paraview(conduit_node* params)
{
  return catch_exceptions("catalyst_results", [&] { return results_paraview(params); });
}
