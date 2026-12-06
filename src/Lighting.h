/* **********************************************************
 * Copyright 2010 Dimitar Vangelovski
 *
 * This file is part of the Gens3 3D Engine.
 *
 * The Gens3 3D Engine is free software; you can redistribute it and/or
 * modify it under the terms of version 2 of the GNU General Public
 * License as published by the Free Software Foundation.
 *
 * The Gens3 3D Engine is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with the Gens3 3D Engine; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA
 * 02110-1301, USA
 * **********************************************************/

#pragma once

#include "Vertex.h"
#include "MeshVertexNormal.h"
#include <vector>

class CScene;

// Material values for the shader, computed with the same formulas the original
// fixed-function code passed to glMaterial*
struct SMaterialParams
{
	float	ambient[4];
	float	diffuse[4];		// alpha = 1 - transparency for the transparent pass
	float	specular[4];
	float	emission[4];
	float	shininess;		// 0..128
};

// Light values, computed with the same formulas the original code passed to glLight*
struct SLightParams
{
	float	position[3];	// world space
	float	ambient[3];
	float	diffuse[3];
	float	specular[3];
	float	quadratic;		// quadratic attenuation (constant attenuation is 1)
};

const int MAX_LIGHTS = 8;	// the original fixed-function limit (GL_LIGHT0..GL_LIGHT7)

// iSubMat = -1 for the material itself; bAlpha selects the transparent-pass variant
SMaterialParams GetMaterialParams(CScene * pScene, int iMatRef, int iSubMat, bool bAlpha);
SMaterialParams GetMaterialParams_NoName();

// all enabled lights (at most MAX_LIGHTS), at their current (possibly animated) positions
void GetLightParams(CScene * pScene, std::vector<SLightParams> &lights);

CMeshVertexNormal CalculateNormal(CVertex v0, CVertex v1, CVertex v2);
