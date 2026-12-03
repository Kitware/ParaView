from os.path import dirname, join, realpath

from paraview.simple import *

# Checks that loading state files decides correctly if vtkMultiBlockDataSets are
# converted to vtkPartitionedDataSetCollections, with the setting on and off.
# The states hold a Sphere feeding a GroupDatasets and differ only in the
# auto_convert_multiblock_datasets attribute of the ServerManagerState element.

scriptdir = dirname(realpath(__file__))

MB = "vtkMultiBlockDataSet"
PDC = "vtkPartitionedDataSetCollection"


def loadedDataType(name, autoConvert):
    ResetSession()
    GetSettingsProxy("GeneralSettings").AutoConvertMultiBlockDataSets = autoConvert
    LoadState(join(scriptdir, "AutoConvertMultiBlockDataSetsState" + name + ".pvsm"))
    group = FindSource("Group")
    group.UpdatePipeline()
    return group.GetDataInformation().GetDataSetTypeAsString()


def check(name, autoConvert, expected):
    dataType = loadedDataType(name, autoConvert)
    assert dataType == expected, "%s state (setting %d): expected %s, got %s" % (
        name,
        autoConvert,
        expected,
        dataType,
    )


# Saved with the conversion: it follows the setting at load time.
check("Converted", 1, PDC)
check("Converted", 0, MB)

# Saved without the conversion: it is never converted.
check("NotConverted", 1, MB)
check("NotConverted", 0, MB)

# Without the record: treated as saved without the conversion.
check("NoRecord", 1, MB)
check("NoRecord", 0, MB)
