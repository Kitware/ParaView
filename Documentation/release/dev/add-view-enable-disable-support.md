# Add vtkSMViewProxy Enable/Disable support

vtkSMViewProxy has a Enable API that was not implemented, it is now implemented,
which let users disable/enable views when needed. A disabled view does not render.

In that context, vtkSMViewProxy::Enable was moved to private and is not protected anymore.
