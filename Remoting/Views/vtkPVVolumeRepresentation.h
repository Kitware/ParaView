// SPDX-FileCopyrightText: Copyright (c) Kitware Inc.
// SPDX-License-Identifier: BSD-3-Clause
/**
 * @class vtkPVVolumeRepresentation
 * @brief Abstract base class for volume representations. Provides some functionality common to
 * volume representations.
 *
 */
#ifndef vtkPVVolumeRepresentation_h
#define vtkPVVolumeRepresentation_h

#include "vtkPVDataRepresentation.h"

#include "vtkNew.h"                 // for vtkNew
#include "vtkPVLODVolume.h"         // for ivars
#include "vtkRemotingViewsModule.h" //needed for exports
#include "vtkSmartPointer.h"        //needed for vtkSmartPointer

class vtkColorTransferFunction;
class vtkDataSet;
class vtkOutlineSource;
class vtkPiecewiseFunction;
class vtkVolumeProperty;

class VTKREMOTINGVIEWS_EXPORT vtkPVVolumeRepresentation : public vtkPVDataRepresentation
{
public:
  vtkTypeMacro(vtkPVVolumeRepresentation, vtkPVDataRepresentation);
  void PrintSelf(ostream& os, vtkIndent indent) override;

  /**
   * Get/Set the visibility for this representation. When the visibility of
   * representation of false, all view passes are ignored.
   */
  void SetVisibility(bool val) override;

  //***************************************************************************
  // Forwarded to Actor.
  void SetOrientation(double, double, double);
  void SetOrigin(double, double, double);
  void SetPickable(int val);
  void SetPosition(double, double, double);
  void SetScale(double, double, double);

  //***************************************************************************
  // Forwarded to vtkVolumeProperty and vtkProperty (when applicable).
  void SetInterpolationType(int val);
  void SetColor(vtkColorTransferFunction* lut);
  void SetScalarOpacity(vtkPiecewiseFunction* pwf);
  void SetScalarOpacityUnitDistance(double val);
  void SetMapScalars(bool);
  void SetMultiComponentsMapping(bool);

  //***************************************************************************
  // For separate opacity array support
  void SetUseSeparateOpacityArray(bool);
  void SelectOpacityArray(int, int, int, int, const char* name);
  void SelectOpacityArrayComponent(int component);

  /**
   * Provides access to the actor used by this representation.
   */
  vtkPVLODVolume* GetActor() { return this->Actor; }

protected:
  vtkPVVolumeRepresentation();
  ~vtkPVVolumeRepresentation() override;

  vtkNew<vtkVolumeProperty> Property;
  vtkSmartPointer<vtkPVLODVolume> Actor;
  vtkNew<vtkOutlineSource> OutlineSource;

  unsigned long DataSize = 0;
  double DataBounds[6];

  bool MapScalars = true;
  bool MultiComponentsMapping = false;

  bool UseSeparateOpacityArray = false;
  std::string OpacityArrayName;
  int OpacityArrayFieldAssociation = -1;
  int OpacityArrayComponent = -1;

  /**
   * Appends a designated opacity component to a scalar array used for color/opacity mapping.
   */
  bool AppendOpacityComponent(vtkDataSet* dataset);

private:
  vtkPVVolumeRepresentation(const vtkPVVolumeRepresentation&) = delete;
  void operator=(const vtkPVVolumeRepresentation&) = delete;
};

#endif // vtkPVVolumeRepresentation_h
