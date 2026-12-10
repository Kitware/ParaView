# Opens Exodus files with dynamic topology, which are named x.g-A, x.g-C, ...
# when the mesh changes over time and only a few files are kept. Any of the
# files opens the whole series, and the blocks have as many cells as their
# topology epoch at each time:
#   times 0, 1: 1 cell (x.g-A)
#   times 5, 6: 6 cells (x.g-D)
#   time 7:     2 cells (x.g-C)

from paraview.simple import *
from paraview import smtesting

smtesting.ProcessCommandLineArguments()

fname = smtesting.DataDir + "/Testing/Data/DynamicTopology/dtio_cyclic.g-C"
reader = OpenDataFile(fname)
assert reader is not None, "no reader for " + fname
assert reader.GetXMLName() == "IOSSReader", \
    "%s is opened by %s, not IOSSReader" % (fname, reader.GetXMLName())

times = list(reader.TimestepValues)
assert times == [0, 1, 5, 6, 7], "the time steps are %s, not [0, 1, 5, 6, 7]" % times

for time, numberOfCells in [(0, 1), (5, 6), (7, 2), (1, 1)]:
    reader.UpdatePipeline(time)
    count = reader.GetDataInformation().GetNumberOfCells()
    assert count == numberOfCells, \
        "%d cells at time %g, not %d" % (count, time, numberOfCells)
