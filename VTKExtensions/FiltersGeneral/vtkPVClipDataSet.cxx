// SPDX-FileCopyrightText: Copyright (c) Kitware Inc.
// SPDX-License-Identifier: BSD-3-Clause
#include "vtkPVClipDataSet.h"

#include "vtkAMRDataObject.h"
#include "vtkAbstractTransform.h"
#include "vtkAppendDataSets.h"
#include "vtkCellData.h"
#include "vtkCompositeDataSet.h"
#include "vtkDataObjectMeshCache.h"
#include "vtkDataObjectTree.h"
#include "vtkDataObjectTreeIterator.h"
#include "vtkDataSet.h"
#include "vtkDataSetTriangleFilter.h"
#include "vtkDemandDrivenPipeline.h"
#include "vtkGeometryFilter.h"
#include "vtkHyperTreeGrid.h"
#include "vtkHyperTreeGridAxisClip.h"
#include "vtkInformation.h"
#include "vtkInformationStringVectorKey.h"
#include "vtkInformationVector.h"
#include "vtkMassProperties.h"
#include "vtkMathUtilities.h"
#include "vtkMeshCacheRunner.h"
#include "vtkNew.h"
#include "vtkNonMergingPointLocator.h"
#include "vtkObjectFactory.h"
#include "vtkPVBox.h"
#include "vtkPVCylinder.h"
#include "vtkPVThreshold.h"
#include "vtkPartitionedDataSetCollection.h"
#include "vtkPlane.h"
#include "vtkPointData.h"
#include "vtkQuadric.h"
#include "vtkSmartPointer.h"
#include "vtkSphere.h"
#include "vtkTableBasedClipDataSet.h"
#include "vtkUnstructuredGrid.h"

#include "Private/vtkEdgesCacheInternal.h"
#include <cstddef>

vtkStandardNewMacro(vtkPVClipDataSet);

namespace
{
//----------------------------------------------------------------------------
struct ClipPlaneInfo
{
  vtkSmartPointer<vtkPlane> Plane;
  double bounds[6];
  double Volume;
};

//----------------------------------------------------------------------------
void RemovePlanesBasedOnBounds(
  double bounds[6], std::vector<vtkSmartPointer<vtkPlane>>& boxPlanes, vtkTypeBool insideOut)
{
  // Try to remove planes that don't need to be checked.
  // If a plane doesn't intersect with the box, then the box is either in the direction of plane
  // normal or the opposite one. If the box is in same direction, then the plane is not needed.
  for (auto it = boxPlanes.begin(); it != boxPlanes.end();)
  {
    auto plane = *it;
    bool remove = false;
    auto intersect = vtkBox::IntersectWithPlane(bounds, plane->GetOrigin(), plane->GetNormal());
    if (intersect == 0)
    {
      // cite https://math.stackexchange.com/questions/1330210/
      double minPoint[3] = { bounds[0], bounds[2], bounds[4] };
      double directionVector[3];
      vtkMath::Subtract(minPoint, plane->GetOrigin(), directionVector);
      double dotProd = vtkMath::Dot(plane->GetNormal(), directionVector);
      // We check for the dot product sign because the plane's normal is pointing
      // outwards (insideOut==1) or inwards (insideOut==0).
      if ((insideOut && dotProd < 0) || (!insideOut && dotProd > 0))
      {
        it = boxPlanes.erase(it);
        remove = true;
      }
    }
    if (!remove)
    {
      ++it;
    }
  }
}

//----------------------------------------------------------------------------
void ReorderPlanesBasedOnBounds(
  double bounds[6], std::vector<vtkSmartPointer<vtkPlane>>& boxPlanes, vtkTypeBool insideOut)
{
  // create a copy of the box planes
  std::vector<vtkSmartPointer<vtkPlane>> boxPlanesQueue(boxPlanes.size());
  std::copy(boxPlanes.begin(), boxPlanes.end(), boxPlanesQueue.begin());
  boxPlanes.clear();

  while (!boxPlanesQueue.empty())
  {
    // It is beneficial to reorder planes based on which one creates the smallest clip result with
    // regard to the bounding box.
    if (boxPlanesQueue.size() > 1)
    {
      // create a cube
      vtkNew<vtkUnstructuredGrid> cube;
      vtkNew<vtkPoints> points;
      points->SetDataTypeToDouble();
      points->InsertNextPoint(bounds[0], bounds[2], bounds[4]);
      points->InsertNextPoint(bounds[1], bounds[2], bounds[4]);
      points->InsertNextPoint(bounds[1], bounds[3], bounds[4]);
      points->InsertNextPoint(bounds[0], bounds[3], bounds[4]);
      points->InsertNextPoint(bounds[0], bounds[2], bounds[5]);
      points->InsertNextPoint(bounds[1], bounds[2], bounds[5]);
      points->InsertNextPoint(bounds[1], bounds[3], bounds[5]);
      points->InsertNextPoint(bounds[0], bounds[3], bounds[5]);
      cube->SetPoints(points);
      vtkNew<vtkIdList> ids;
      ids->InsertNextId(0);
      ids->InsertNextId(1);
      ids->InsertNextId(2);
      ids->InsertNextId(3);
      ids->InsertNextId(4);
      ids->InsertNextId(5);
      ids->InsertNextId(6);
      ids->InsertNextId(7);
      cube->InsertNextCell(VTK_HEXAHEDRON, ids);

      std::vector<ClipPlaneInfo> clipPlaneInfo(boxPlanesQueue.size());
      for (size_t i = 0; i < boxPlanesQueue.size(); ++i)
      {
        auto& plane = boxPlanesQueue[i];
        // clip the cube with the plane
        vtkNew<vtkTableBasedClipDataSet> clip;
        clip->SetInputData(cube);
        clip->SetInsideOut(insideOut);
        clip->SetClipFunction(plane);
        // triangulate it because vtkMassProperties only works with triangles
        vtkNew<vtkDataSetTriangleFilter> tri;
        tri->SetInputConnection(clip->GetOutputPort());
        // extract surface
        vtkNew<vtkGeometryFilter> geom;
        geom->SetInputConnection(tri->GetOutputPort());
        // Compute Volume. Note: GetVolume calls Update()
        vtkNew<vtkMassProperties> mass;
        mass->SetInputConnection(geom->GetOutputPort());
        clipPlaneInfo[i].Volume = mass->GetVolume();
        clipPlaneInfo[i].Plane = plane;
        geom->GetOutput()->GetBounds(clipPlaneInfo[i].bounds);
      }
      // sort planes based on volume
      std::sort(clipPlaneInfo.begin(), clipPlaneInfo.end(),
        [](const ClipPlaneInfo& a, const ClipPlaneInfo& b) { return a.Volume < b.Volume; });
      // put the best plane in the output
      boxPlanes.push_back(clipPlaneInfo[0].Plane);
      // update the bounds for the next iteration
      std::copy(clipPlaneInfo[0].bounds, clipPlaneInfo[0].bounds + 6, bounds);
      // put the remaining planes in the queue
      boxPlanesQueue.resize(boxPlanesQueue.size() - 1);
      for (size_t i = 1; i < clipPlaneInfo.size(); ++i)
      {
        boxPlanesQueue[i - 1] = clipPlaneInfo[i].Plane;
      }
    }
    else if (boxPlanesQueue.size() == 1)
    {
      // just add the plane
      boxPlanes.push_back(boxPlanesQueue[0]);
      boxPlanesQueue.clear();
    }
  }
}

constexpr vtkIdType VTK_MINIMUM_CELLS_TO_REORDER_PLANES = 1000000;

//----------------------------------------------------------------------------
std::vector<vtkSmartPointer<vtkPlane>> CreateClippingPlanes(
  vtkDataSet* input, vtkPVBox* pvBox, int insideOut)
{
  // create 6 implicit functions planes representing the faces of the box
  vtkAbstractTransform* transform = pvBox->GetTransform();
  double bounds[6];
  pvBox->GetBounds(bounds);
  // get the bounds of the dataset
  double dataBounds[6];
  input->GetBounds(dataBounds);
  std::vector<vtkSmartPointer<vtkPlane>> boxPlanes;
  boxPlanes.reserve(6);
  for (int i = 0; i < 3; i++)
  {
    for (int j = 0; j < 2; j++)
    {
      auto plane = vtkSmartPointer<vtkPlane>::New();
      double origin[3] = { 0, 0, 0 };
      double normal[3] = { 0, 0, 0 };
      if (j == 0)
      {
        normal[i] = insideOut ? -1 : 1;
        origin[0] = bounds[0];
        origin[1] = bounds[2];
        origin[2] = bounds[4];
      }
      else
      {
        normal[i] = insideOut ? 1 : -1;
        origin[0] = bounds[1];
        origin[1] = bounds[3];
        origin[2] = bounds[5];
      }
      // it's more efficient to transform the origin and normal once rather than
      // transform all the points of the input.
      if (transform)
      {
        auto inverse = transform->GetInverse();
        inverse->TransformNormalAtPoint(origin, normal, normal);
        inverse->TransformPoint(origin, origin);
      }
      plane->SetOrigin(origin);
      plane->SetNormal(normal);

      boxPlanes.push_back(plane);
    }
  }
  // remove planes that don't need to be checked.
  RemovePlanesBasedOnBounds(dataBounds, boxPlanes, insideOut);

  // This optimization has a small but constant overhead that depends on the number of the
  // preserved planes. It should be used only if the dataset is big enough.
  if (input->GetNumberOfCells() >= VTK_MINIMUM_CELLS_TO_REORDER_PLANES)
  {
    ::ReorderPlanesBasedOnBounds(dataBounds, boxPlanes, insideOut);
  }
  return boxPlanes;
}
}

//----------------------------------------------------------------------------
vtkPVClipDataSet::vtkPVClipDataSet(vtkImplicitFunction* vtkNotUsed(cf))
  : EdgesCache(std::make_unique<vtkEdgesCacheInternal>(
      vtkTableBasedClipDataSet::GetPointTypesArrayName(), vtkTableBasedClipDataSet::InputPoint))
{
  // setting NumberOfOutputPorts to 1 because ParaView does not allow you to
  // generate the clipped output
  this->SetNumberOfOutputPorts(1);

  this->UseAMRDualClipForAMR = true;
  this->ExactBoxClip = false;
  this->GenerateClipPointTypesOn(); // needed by cache
  this->MeshCache->SetConsumer(this);
  this->MeshCache->ForwardAttribute(vtkDataObject::CELL);
  this->MeshCache->AddPreservedCachedArray(vtkTableBasedClipDataSet::GetPointTypesArrayName());
  this->MeshCache->AddPreservedCachedArray(vtkDataObjectMeshCache::GetDefaultIdsName());
}

//----------------------------------------------------------------------------
vtkPVClipDataSet::~vtkPVClipDataSet() = default;

//----------------------------------------------------------------------------
void vtkPVClipDataSet::PrintSelf(ostream& os, vtkIndent indent)
{
  this->Superclass::PrintSelf(os, indent);
  os << indent << "UseAMRDualClipForAMR: " << this->UseAMRDualClipForAMR << endl;
}

//----------------------------------------------------------------------------
int vtkPVClipDataSet::RequestData(
  vtkInformation* request, vtkInformationVector** inputVector, vtkInformationVector* outputVector)
{
  vtkInformation* inInfo = inputVector[0]->GetInformationObject(0);

  if (!inInfo)
  {
    vtkErrorMacro(<< "Failed to get input information.");
    return 0;
  }

  vtkDataObject* inDataObj = inInfo->Get(vtkDataObject::DATA_OBJECT());

  if (!inDataObj)
  {
    vtkErrorMacro(<< "Failed to get input data object.");
    return 0;
  }

  vtkInformation* outInfo = outputVector->GetInformationObject(0);
  if (!outInfo)
  {
    vtkErrorMacro(<< "Failed to get output information.");
  }

  vtkDataObject* outDataObj = outInfo->Get(vtkDataObject::DATA_OBJECT());
  if (!outDataObj)
  {
    vtkErrorMacro(<< "Failed to get output data object.");
  }

  // when clip function is nullptr clip is based on scalars: static mesh cannot be ensured.
  if (!this->GetClipFunction() || !this->GetUseMeshCache())
  {
    this->MeshCache->InvalidateCache();
  }

  vtkMeshCacheRunner runner{ this->MeshCache, inDataObj, outDataObj, true };
  if (runner.GetCacheLoaded())
  {
    outDataObj->GetInformation()->Remove(vtkDataObject::DATA_TIME_STEP());
    return this->EdgesCache->UpdateAttributes(inDataObj, outDataObj);
  }

  this->EdgesCache->InvalidateCache();

  return this->ClipDataObject(request, inputVector, outputVector) ? 1 : 0;
}

//----------------------------------------------------------------------------
bool vtkPVClipDataSet::ClipLeaf(
  vtkInformation* request, vtkInformationVector** inputVector, vtkInformationVector* outputVector)
{
  vtkDataObject* inDataObj = vtkDataObject::GetData(inputVector[0]);
  vtkDataObject* outDataObj = vtkDataObject::GetData(outputVector);

  if (vtkDataSet::SafeDownCast(inDataObj)) // For vtkDataSet.
  {
    if (this->GetClipFunction())
    {
      return this->ClipUsingSuperclass(request, inputVector, outputVector);
    }

    vtkDataSet* ds = vtkDataSet::SafeDownCast(inDataObj);
    if (!ds)
    {
      return true;
    }

    int association = this->GetInputArrayAssociation(0, ds);
    // If using point scalars.
    if (association == vtkDataObject::FIELD_ASSOCIATION_POINTS)
    {
      return this->ClipUsingSuperclass(request, inputVector, outputVector);
    } // End if using point scalars.
    else if (association == vtkDataObject::FIELD_ASSOCIATION_CELLS)
    {
      // Use vtkPVThreshold here.
      return this->ClipUsingThreshold(request, inputVector, outputVector);
    }
    else
    {
      vtkErrorMacro("Unhandled association: " << association);
      return false;
    }
  } // End for vtkDataSet.
  else if (vtkHyperTreeGrid::SafeDownCast(inDataObj))
  {
    //  Using Scalar
    if (!this->ClipFunction)
    {
      return this->ClipUsingThreshold(request, inputVector, outputVector);
    }
    vtkPlane* plane = vtkPlane::SafeDownCast(this->ClipFunction);
    vtkPVBox* box = vtkPVBox::SafeDownCast(this->ClipFunction);
    vtkSphere* sphere = vtkSphere::SafeDownCast(this->ClipFunction);
    vtkQuadric* quadric = vtkQuadric::SafeDownCast(this->ClipFunction);
    vtkPVCylinder* cylinder = vtkPVCylinder::SafeDownCast(this->ClipFunction);
    vtkNew<vtkHyperTreeGridAxisClip> htgClip;
    if (plane)
    {
      double* normal = plane->GetNormal();
      if (!vtkMathUtilities::NearlyEqual(normal[0], 1.0) &&
        !vtkMathUtilities::NearlyEqual(normal[1], 1.0) &&
        !vtkMathUtilities::NearlyEqual(normal[2], 1.0))
      {
        htgClip->SetClipTypeToQuadric();
        htgClip->SetQuadricCoefficients(0.0, 0.0, 0.0, 0.0, 0.0, 0.0, normal[0], normal[1],
          normal[2], plane->EvaluateFunction(0.0, 0.0, 0.0));
      }
      else
      {
        htgClip->SetClipTypeToPlane();
        htgClip->SetPlanePosition(-plane->EvaluateFunction(0.0, 0.0, 0.0));
        int planeNormalAxis = 0;
        if (normal[1] > normal[0])
        {
          planeNormalAxis = 1;
        }
        if (normal[2] > normal[0])
        {
          planeNormalAxis = 2;
        }
        htgClip->SetPlanePosition(-plane->EvaluateFunction(0.0, 0.0, 0.0));
        htgClip->SetPlaneNormalAxis(planeNormalAxis);
      }
    }
    else if (box)
    {
      htgClip->SetClipTypeToBox();
      double position[3], scale[3];
      box->GetPosition(position);
      box->GetScale(scale);
      htgClip->SetBounds(box->GetBounds());
      htgClip->SetBounds(position[0], position[0] + scale[0], position[1], position[1] + scale[1],
        position[2], position[2] + scale[2]);
    }
    else if (sphere)
    {
      htgClip->SetClipTypeToQuadric();
      double center[3], radius = sphere->GetRadius();
      sphere->GetCenter(center);
      htgClip->SetQuadricCoefficients(1.0, 1.0, 1.0, 0.0, 0.0, 0.0, -2.0 * center[0],
        -2.0 * center[1], -2.0 * center[2],
        -radius * radius + center[0] * center[0] + center[1] * center[1] + center[2] * center[2]);
    }
    else if (cylinder)
    {
      htgClip->SetClipTypeToQuadric();
      double* axis = cylinder->GetOrientedAxis();
      double radius = cylinder->GetRadius();
      double* center = cylinder->GetCenter();
      htgClip->SetQuadricCoefficients(axis[1] * axis[1] + axis[2] * axis[2],
        axis[0] * axis[0] + axis[2] * axis[2], axis[0] * axis[0] + axis[1] * axis[1],
        -2.0 * axis[0] * axis[1], -2.0 * axis[1] * axis[2], -2.0 * axis[0] * axis[2],
        -2.0 * center[0] * (axis[1] * axis[1] + axis[2] * axis[2]) +
          2 * center[1] * axis[0] * axis[1] + 2 * center[2] * axis[0] * axis[2],
        -2.0 * center[1] * (axis[0] * axis[0] + axis[2] * axis[2]) +
          2 * center[0] * axis[0] * axis[1] + 2 * center[2] * axis[1] * axis[2],
        -2.0 * center[2] * (axis[0] * axis[0] + axis[1] * axis[1]) +
          2 * center[1] * axis[2] * axis[1] + 2 * center[0] * axis[0] * axis[2],
        -radius * radius + center[0] * center[0] * (axis[1] * axis[1] + axis[2] * axis[2]) +
          center[1] * center[1] * (axis[0] * axis[0] + axis[2] * axis[2]) +
          center[2] * center[2] * (axis[0] * axis[0] + axis[1] * axis[1]) -
          2.0 *
            (axis[0] * axis[1] * center[0] * center[1] + axis[1] * axis[2] * center[1] * center[2] +
              axis[0] * axis[2] * center[0] * center[2]));
    }
    else if (quadric)
    {
      htgClip->SetClipTypeToQuadric();
      htgClip->SetQuadric(quadric);
    }
    else
    {
      vtkErrorMacro(<< "Clipping function not supported");
      return false;
    }
    htgClip->SetInsideOut(this->GetInsideOut() != 0);
    htgClip->SetInputData(0, vtkHyperTreeGrid::SafeDownCast(inDataObj));
    htgClip->Update();
    outDataObj->ShallowCopy(htgClip->GetOutput(0));
    return true;
  }

  return true;
}

//----------------------------------------------------------------------------
int vtkPVClipDataSet::ClipUsingThreshold(
  vtkInformation*, vtkInformationVector** inputVector, vtkInformationVector* outputVector)
{
  vtkDataObject* inputDO = vtkDataObject::GetData(inputVector[0], 0);
  vtkDataObject* outputDO = vtkDataObject::GetData(outputVector, 0);

  vtkNew<vtkPVThreshold> threshold;

  vtkDataObject* inputClone = inputDO->NewInstance();
  inputClone->ShallowCopy(inputDO);
  threshold->SetInputData(inputClone);
  inputClone->FastDelete();
  threshold->SetInputArrayToProcess(0, this->GetInputArrayInformation(0));

  if (this->GetInsideOut())
  {
    threshold->SetThresholdFunction(vtkThreshold::THRESHOLD_LOWER);
    threshold->SetLowerThreshold(this->GetValue());
  }
  else
  {
    threshold->SetThresholdFunction(vtkThreshold::THRESHOLD_UPPER);
    threshold->SetUpperThreshold(this->GetValue());
  }

  threshold->Update();
  outputDO->ShallowCopy(threshold->GetOutputDataObject(0));
  return 1;
}

//----------------------------------------------------------------------------
int vtkPVClipDataSet::ClipUsingSuperclass(
  vtkInformation* request, vtkInformationVector** inputVector, vtkInformationVector* outputVector)
{
  if (vtkPVBox* pvBox = vtkPVBox::SafeDownCast(this->GetClipFunction()))
  {
    if (this->ExactBoxClip)
    {
      int retVal = 1;
      vtkSmartPointer<vtkDataSet> currentInputDO = vtkDataSet::GetData(inputVector[0], 0);
      vtkDataObject* outputDO = vtkDataObject::GetData(outputVector, 0);
      auto boxPlanes = ::CreateClippingPlanes(currentInputDO, pvBox, this->GetInsideOut());

      if (this->GetInsideOut())
      {
        for (const auto& plane : boxPlanes)
        {
          this->ClipFunction = plane; // temporarily set it without changing MTime of the filter

          // Creating new input and output information.
          vtkNew<vtkInformationVector> newInInfoVec, newOutInfoVec;
          vtkNew<vtkInformation> newInInfo, newOutInfo;
          newInInfoVec->SetInformationObject(0, newInInfo);
          newOutInfoVec->SetInformationObject(0, newOutInfo);
          vtkInformationVector* newInInfoVecPtr = newInInfoVec.GetPointer();

          // Creating new output information.
          vtkNew<vtkUnstructuredGrid> usGrid;
          newInInfo->Set(vtkDataObject::DATA_OBJECT(), currentInputDO);
          newOutInfo->Set(vtkDataObject::DATA_OBJECT(), usGrid);
          retVal = retVal && this->ClipUsingSuperclass(request, &newInInfoVecPtr, newOutInfoVec);
          currentInputDO = usGrid;
        }
        outputDO->ShallowCopy(currentInputDO);
      }
      else
      {
        vtkNew<vtkAppendDataSets> append;
        append->MergePointsOn();
        for (const auto& plane : boxPlanes)
        {
          this->ClipFunction = plane; // temporarily set it without changing MTime of the filter
          this->InsideOut = 1;        // temporarily set it without changing MTime of the filter

          // Creating new input and output information.
          vtkNew<vtkInformationVector> newInInfoVec, newOutInfoVec;
          vtkNew<vtkInformation> newInInfo, newOutInfo;
          newInInfoVec->SetInformationObject(0, newInInfo);
          newOutInfoVec->SetInformationObject(0, newOutInfo);
          vtkInformationVector* newInInfoVecPtr = newInInfoVec.GetPointer();

          // Creating new output information.
          vtkNew<vtkUnstructuredGrid> tempOutput, tempClippedOutput;
          newInInfo->Set(vtkDataObject::DATA_OBJECT(), currentInputDO);
          newOutInfo->Set(vtkDataObject::DATA_OBJECT(), tempOutput);
          // Get the first clip and append the output
          retVal = retVal && this->ClipUsingSuperclass(request, &newInInfoVecPtr, newOutInfoVec);
          append->AddInputData(tempOutput);

          this->InsideOut = 0; // set it back to original
          // If the plane is not the last one, we need to clip the output again
          if (plane != boxPlanes.back())
          {
            // Get the other side of the clip to use as further input.
            newOutInfo->Set(vtkDataObject::DATA_OBJECT(), tempClippedOutput);
            retVal = retVal && this->ClipUsingSuperclass(request, &newInInfoVecPtr, newOutInfoVec);
            currentInputDO = tempClippedOutput;
          }
        }
        append->Update();
        outputDO->ShallowCopy(append->GetOutput());
      }
      this->ClipFunction = pvBox; // set back to original clip function
      return retVal;
    }
  }

  vtkDataObject* inputDO = vtkDataObject::GetData(inputVector[0], 0);
  vtkDataObject* outputDO = vtkDataObject::GetData(outputVector, 0);

  vtkNew<Superclass> instance;
  instance->SetInsideOut(this->GetInsideOut());
  instance->SetValue(this->GetValue());
  instance->SetUseValueAsOffset(this->GetUseValueAsOffset());
  instance->SetClipFunction(this->GetClipFunction());
  instance->SetGenerateClipScalars(this->GetGenerateClipScalars());
  instance->SetMergeTolerance(this->GetMergeTolerance());
  instance->SetGenerateClippedOutput(this->GetGenerateClippedOutput());
  instance->SetOutputPointsPrecision(this->GetOutputPointsPrecision());
  instance->SetBatchSize(this->GetBatchSize());
  instance->SetGenerateClipPointTypes(true);

  // Dataset with "normals" will use non merging point locator instead of vtkMergePoints to avoid
  // potential artefacts
  vtkDataSet* inputDS = vtkDataSet::SafeDownCast(inputDO);
  vtkNew<vtkNonMergingPointLocator> locator;
  if (inputDS->GetPointData()->GetNormals() || inputDS->GetCellData()->GetNormals())
  {
    instance->SetLocator(locator);
  }

  instance->SetInputDataObject(inputDO);
  instance->SetInputArrayToProcess(0, this->GetInputArrayInformation(0));
  if (instance->Update())
  {
    outputDO->ShallowCopy(instance->GetOutput());
    if (instance->GetClippedOutput())
    {
      this->GetClippedOutput()->ShallowCopy(instance->GetClippedOutput());
    }
    return 1;
  }

  vtkErrorMacro("Internal update fails");
  return 0;
}

//----------------------------------------------------------------------------
void vtkPVClipDataSet::InitializeOutput(vtkDataObjectTree* treeInput, vtkDataObjectTree* treeOutput)
{
  // initialize output: polydata everywhere
  treeOutput->CopyStructure(treeInput);

  vtkSmartPointer<vtkDataObjectTreeIterator> outIter;
  outIter.TakeReference(treeOutput->NewTreeIterator());
  outIter->SkipEmptyNodesOff();
  outIter->VisitOnlyLeavesOn();

  for (outIter->InitTraversal(); !outIter->IsDoneWithTraversal(); outIter->GoToNextItem())
  {
    vtkNew<vtkUnstructuredGrid> newOutput;
    treeOutput->SetDataSet(outIter, newOutput);
  }
}

//----------------------------------------------------------------------------
bool vtkPVClipDataSet::ClipDataObject(
  vtkInformation* request, vtkInformationVector** inputVector, vtkInformationVector* outputVector)
{
  auto treeInput = vtkDataObjectTree::GetData(inputVector[0]);
  auto treeOutput = vtkDataObjectTree::GetData(outputVector);

  if (treeInput && treeOutput)
  {
    this->InitializeOutput(treeInput, treeOutput);

    bool ret = true;

    // Internal API expect vtkInformationVector for each leaf.
    // Duplicate those from current pipeline and replace DATA_OBJECT by leaf.
    vtkNew<vtkInformationVector> outLeafVector;
    outLeafVector->Copy(outputVector, 1);
    vtkNew<vtkInformationVector> inLeafVector;
    inLeafVector->Copy(inputVector[0], 1);
    std::vector<vtkInformationVector*> inLeafVectors;
    inLeafVectors.push_back(inLeafVector);

    vtkSmartPointer<vtkDataObjectTreeIterator> outIter;
    outIter.TakeReference(treeOutput->NewTreeIterator());
    outIter->SkipEmptyNodesOff();
    outIter->VisitOnlyLeavesOn();

    vtkSmartPointer<vtkDataObjectTreeIterator> inputIter;
    inputIter.TakeReference(treeInput->NewTreeIterator());
    inputIter->SkipEmptyNodesOff();
    inputIter->VisitOnlyLeavesOn();

    std::size_t numberOfLeaves = 0;
    for (inputIter->InitTraversal(); !inputIter->IsDoneWithTraversal(); inputIter->GoToNextItem())
    {
      numberOfLeaves += 1;
    }

    outIter->InitTraversal();
    std::size_t currentLeaf = 0;
    for (inputIter->GoToFirstItem();
         !inputIter->IsDoneWithTraversal() && !this->CheckAbortAndInvoke();
         inputIter->GoToNextItem())
    {
      this->UpdateProgress(static_cast<double>(currentLeaf) / numberOfLeaves);
      currentLeaf += 1;
      auto inputLeaf = vtkDataSet::SafeDownCast(inputIter->GetCurrentDataObject());
      inLeafVector->GetInformationObject(0)->Set(vtkDataObject::DATA_OBJECT(), inputLeaf);

      auto outLeaf = vtkUnstructuredGrid::SafeDownCast(outIter->GetCurrentDataObject());
      vtkInformation* outInfo = outLeafVector->GetInformationObject(0);
      outInfo->Set(vtkDataObject::DATA_OBJECT(), outLeaf);

      ret = ret && this->ClipLeaf(request, inLeafVectors.data(), outLeafVector);
      outIter->GoToNextItem();
    }
    return ret;
  }

  return this->ClipLeaf(request, inputVector, outputVector);
}

//----------------------------------------------------------------------------
int vtkPVClipDataSet::RequestDataObject(vtkInformation* vtkNotUsed(request),
  vtkInformationVector** inputVector, vtkInformationVector* outputVector)
{
  vtkInformation* inInfo = inputVector[0]->GetInformationObject(0);
  auto inputDO = vtkDataObject::GetData(inInfo);
  if (!inInfo)
  {
    return 0;
  }

  vtkInformation* outInfo = outputVector->GetInformationObject(0);

  vtkDataObject* newOutput = nullptr;
  if (vtkHyperTreeGrid::SafeDownCast(inputDO))
  {
    if (!vtkHyperTreeGrid::GetData(outInfo))
    {
      newOutput = vtkHyperTreeGrid::New();
    }
  }
  else if (vtkAMRDataObject::SafeDownCast(inputDO))
  {
    // The clipped blocks are not vtkUniformGrid, so the output is a
    // vtkPartitionedDataSetCollection with the structure of the AMR.
    auto output = vtkDataObject::GetData(outInfo);
    if (!output || output->GetDataObjectType() != VTK_PARTITIONED_DATA_SET_COLLECTION)
    {
      newOutput = vtkPartitionedDataSetCollection::New();
    }
  }
  else if (vtkCompositeDataSet::SafeDownCast(inputDO))
  {
    if (!vtkCompositeDataSet::GetData(outInfo))
    {
      vtkCompositeDataSet* compositeInput = vtkCompositeDataSet::SafeDownCast(inputDO);
      newOutput = compositeInput->NewInstance();
    }
  }
  else
  {
    if (!vtkUnstructuredGrid::GetData(outInfo))
    {
      newOutput = vtkUnstructuredGrid::New();
    }
  }

  if (newOutput)
  {
    outInfo->Set(vtkDataObject::DATA_OBJECT(), newOutput);
    this->GetOutputPortInformation(0)->Set(
      vtkDataObject::DATA_EXTENT_TYPE(), newOutput->GetExtentType());
    newOutput->FastDelete();
  }
  return 1;
}

//----------------------------------------------------------------------------
int vtkPVClipDataSet::FillInputPortInformation(int port, vtkInformation* info)
{
  this->Superclass::FillInputPortInformation(port, info);
  info->Append(vtkAlgorithm::INPUT_REQUIRED_DATA_TYPE(), "vtkCompositeDataSet");
  return 1;
}

//----------------------------------------------------------------------------
int vtkPVClipDataSet::FillOutputPortInformation(int vtkNotUsed(port), vtkInformation* info)
{
  info->Set(vtkDataObject::DATA_TYPE_NAME(), "vtkDataObject");
  return 1;
}
