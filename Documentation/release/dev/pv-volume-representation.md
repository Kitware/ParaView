## vtkVolumeRepresentation is now vtkPVVolumeRepresentation

ParaView's base class for volume representations, `vtkVolumeRepresentation`,
is now `vtkPVVolumeRepresentation`. VTK's `VTK::ViewsScivis` module has a
`vtkVolumeRepresentation` of its own, and the two classes could not be loaded
together.

The old name still works, deprecated, as long as `VTK::ViewsScivis` is not
built. Plugins that derive from `vtkVolumeRepresentation` should switch to
`vtkPVVolumeRepresentation` and include `vtkPVVolumeRepresentation.h`.
