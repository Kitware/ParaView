# Tests that the scalar bar range computation does not crash when the lookup
# table is in "Component" mode with a component that is out of range for the
# color array of one of the representations sharing that lookup table.
# See paraview/paraview#23453.

from paraview.simple import *

sphere = Sphere()
scalar = Calculator(Input=sphere, Function="coordsX", ResultArrayName="pressure")
vector = Calculator(Input=sphere, Function="coords", ResultArrayName="pressure")

view = CreateView("RenderView")

# Single representation: component 1 does not exist for a scalar array.
scalarRep = Show(scalar, view)
ColorBy(scalarRep, ("POINTS", "pressure"))
lut = GetColorTransferFunction("pressure")
lut.VectorMode = "Component"
lut.VectorComponent = 1
scalarRep.SetScalarBarVisibility(view, True)
Render(view)

# Two representations sharing the "pressure" lookup table, one with a scalar
# array and one with a vector array, colored by the Y component.
vectorRep = Show(vector, view)
ColorBy(vectorRep, ("POINTS", "pressure", "Y"))
vectorRep.SetScalarBarVisibility(view, True)
Render(view)

# The scalar bar range must only account for the vector array's Y component.
scalarBar = GetScalarBar(lut, view)
yRange = vector.PointData["pressure"].GetRange(1)
assert abs(scalarBar.DataRangeMin - yRange[0]) < 1e-6, \
    "Unexpected scalar bar range min %s, expected %s" % (scalarBar.DataRangeMin, yRange[0])
assert abs(scalarBar.DataRangeMax - yRange[1]) < 1e-6, \
    "Unexpected scalar bar range max %s, expected %s" % (scalarBar.DataRangeMax, yRange[1])
