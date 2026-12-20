// SPDX-FileCopyrightText: Copyright (c) Kitware Inc.
// SPDX-License-Identifier: BSD-3-Clause
/**
 * @file vtkVolumeRepresentation.h
 * @brief The old name of vtkPVVolumeRepresentation.
 *
 * vtkVolumeRepresentation was renamed vtkPVVolumeRepresentation because
 * VTK::ViewsScivis has a class named vtkVolumeRepresentation. This header is
 * only installed when VTK::ViewsScivis is not built.
 */
#ifndef vtkVolumeRepresentation_h
#define vtkVolumeRepresentation_h

#include "vtkPVVolumeRepresentation.h"
#include "vtkParaViewDeprecation.h" // for PARAVIEW_DEPRECATED_IN_6_3_0

using vtkVolumeRepresentation PARAVIEW_DEPRECATED_IN_6_3_0(
  "Use vtkPVVolumeRepresentation instead.") = vtkPVVolumeRepresentation;

#endif // vtkVolumeRepresentation_h
