#pragma once

#include "MeshData.h"

struct aiMesh;

MeshData ConvertAssimpMesh(const aiMesh& source);
