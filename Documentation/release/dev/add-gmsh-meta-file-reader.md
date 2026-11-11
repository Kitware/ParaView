## Gmsh Meta-File Reader

The **GmshIO** plugin has a new **Gmsh Meta-File Reader** (`vtkGmshMetaFileReader`) for the `.mshi` meta-files that
the **GmshReader** plugin reads: partitioned `.msh` files, field files per time step and adaptive refinement of
high-order fields. It outputs a `vtkPartitionedDataSetCollection` with one partition per `.msh` file. The **GmshIO**
plugin now requires Gmsh 4.12 or newer.
