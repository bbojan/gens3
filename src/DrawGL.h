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

#include "common.h"
#include "3DMath.h"
#include "Lighting.h"
#include <vector>

class CScene;
class CMesh;

// Shader-based renderer (OpenGL 3.3+ core / OpenGL ES 3.0 / WebGL 2).
// It reproduces the original fixed-function look: flat per-face normals, positional
// lights with quadratic attenuation, local-viewer specular, GL_MODULATE texturing,
// and a back-to-front sorted, blended, two-sided pass for transparent faces.
// F6 switches to the "enhanced" mode: per-pixel lighting with the smooth vertex normals
// exported from 3ds Max (smoothing groups), which the original ignored.
class CDrawGL
{
public:
	CDrawGL();
	~CDrawGL();

	bool	InitializeGL(CScene * pScene);
	void	DeinitializeGL();

	// call once per frame before drawing (matrices are column-major, OpenGL style)
	void	SetView(const float projection[16], const float view[16], const CVector &vCameraPos);

	void	DrawNonTransparentSurfaces(CScene * pScene);
	void	DrawTransparentSurfaces(CScene * pScene);
	void	AnimateObjects(CScene * pScene);

	// extra point lights for this frame (the shotgun's balls and muzzle flash)
	void	SetExtraLights(const std::vector<SLightParams> &lights) { m_ExtraLights = lights; }

	// glowing balls: centre, radius, colour (emission); drawn with the opaque geometry
	struct SBallGL
	{
		float	pos[3];
		float	radius;
		float	color[3];
	};
	void	DrawBalls(CScene * pScene, const std::vector<SBallGL> &balls);

	// the double-barrelled shotgun in front of the camera (basis vectors are unit length)
	void	DrawGun(CScene * pScene, const CVector &vPos, const CVector &vForward, const CVector &vRight, const CVector &vUp, float fRecoil);

	// F6: original lighting (per-vertex, flat normals) or enhanced (per-pixel, smooth normals)
	void	TogglePerPixelLighting() { m_bPerPixel = !m_bPerPixel; }
	bool	IsPerPixelLighting() const { return m_bPerPixel; }

public:
	struct SVertexGL
	{
		float	px, py, pz;
		float	nx, ny, nz;		// flat face normal (original look)
		float	u, v;
		float	sx, sy, sz;		// smooth vertex normal from the level (enhanced look)
	};

private:
	struct SMaterialGL
	{
		SMaterialParams	params;
		unsigned int	texture;	// GL texture name
	};

	struct SRange
	{
		int	first;		// first vertex in the VBO
		int	count;		// vertex count
		int	material;	// index into m_Materials
	};

	struct SGeomDraw
	{
		int					geom;		// index of the CGeomObject in the scene
		bool				animated;	// vertices change every frame
		int					first;		// first vertex of this object in the VBO
		std::vector<int>	faces;		// face indices, in VBO order
		std::vector<SRange>	ranges;
	};

	struct STransparentFace
	{
		int		geom;
		int		face;
		int		material;
		float	depth;	// view-space z of the face centre (sort key)
	};

	bool	CreateProgram();
	int		AddMaterial(CScene * pScene, int iMatRef, int iSubMat, bool bAlpha);
	void	FillFace(CMesh * pMesh, int iGeom, int iFace, SVertexGL * pOut);
	void	SetFrameUniforms(CScene * pScene, bool bTwoSided);
	void	SetMaterialUniforms(int iMaterial);
	void	SetMaterialDirect(const SMaterialParams &params, unsigned int uTexture);
	void	BuildExtraMeshes();
	void	DrawDynamic(const std::vector<SVertexGL> &vertices, int iFirst, int iCount);

private:
	unsigned int	m_uProgram;
	unsigned int	m_uOpaqueVAO, m_uOpaqueVBO;
	unsigned int	m_uTransVAO, m_uTransVBO;

	std::vector<SMaterialGL>		m_Materials;
	std::vector<SGeomDraw>			m_OpaqueGeoms;
	std::vector<STransparentFace>	m_TransFaces;
	std::vector<SVertexGL>			m_TransVertices;	// rebuilt every frame in sorted order
	std::vector<CVector>			m_GeomRotation;		// current animation angles per object (rotate smooth normals)
	std::vector<bool>				m_GeomRotated;

	std::vector<SLightParams>		m_ExtraLights;
	std::vector<SVertexGL>			m_SphereMesh;		// unit sphere, centred on 0
	std::vector<SVertexGL>			m_GunMesh;			// gun space: x right, y up, z forward
	int								m_iGunMetalCount;	// the first vertices are metal, the rest wood
	std::vector<SVertexGL>			m_DynVertices;
	unsigned int					m_uDynVAO, m_uDynVBO;
	int								m_iDynCapacity;		// vertices
	unsigned int					m_uWhiteTexture;

	float	m_fViewProj[16];
	float	m_fView[16];
	CVector	m_vCameraPos;
	bool	m_bPerPixel;
	int		m_iBoundMaterial;

	// uniform locations
	int		m_locViewProj, m_locCameraPos, m_locPerPixel, m_locTwoSided, m_locTexture;
	int		m_locLightCount, m_locLightPos, m_locLightAmb, m_locLightDif, m_locLightSpe, m_locLightQuad;
	int		m_locMatAmb, m_locMatDif, m_locMatSpe, m_locMatEmi, m_locMatShin;
};
