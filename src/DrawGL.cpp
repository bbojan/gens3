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

#include "common.h"
#include "DrawGL.h"
#include "App.h"
#include "ImageGL.h"
#include "Lighting.h"
#include "3DMath.h"
#include "MeshFace.h"
#include "MeshTface.h"
#include "TextureUVW.h"
#include "Material.h"
#include "SubMaterial.h"
#include "MapDiffuse.h"
#include "GeomObject.h"
#include "Mesh.h"
#include "MeshTVertList.h"
#include "MeshTFaceList.h"
#include "Scene.h"
#include "AnimObject.h"
#include "LightObject.h"

#include <algorithm>
#include <stddef.h>

#define	MAX_TEXTURES 10000
extern unsigned int	g_iTexture[MAX_TEXTURES];

///////////////////////////////////////////////////////////////////////////////////////////////////
// Shaders

#ifdef __EMSCRIPTEN__
static const char * s_strShaderHeader = "#version 300 es\nprecision highp float;\nprecision highp int;\n";
#else
static const char * s_strShaderHeader = "#version 330 core\n";
#endif

// The fixed-function lighting equation (OpenGL 1.x, single colour, local viewer):
//   colour = emission + sum over lights of attenuation * (ambient + diffuse + specular)
//   attenuation = 1 / (1 + quadratic * d^2), clamped to [0, 1] at the end
static const char * s_strShadeFunction =
	"uniform vec3  u_cameraPos;\n"
	"uniform int   u_perPixel;\n"
	"uniform int   u_twoSided;\n"
	"uniform int   u_lightCount;\n"
	"uniform vec3  u_lightPos[8];\n"
	"uniform vec3  u_lightAmb[8];\n"
	"uniform vec3  u_lightDif[8];\n"
	"uniform vec3  u_lightSpe[8];\n"
	"uniform float u_lightQuad[8];\n"
	"uniform vec4  u_matAmb;\n"
	"uniform vec4  u_matDif;\n"
	"uniform vec4  u_matSpe;\n"
	"uniform vec4  u_matEmi;\n"
	"uniform float u_matShin;\n"
	"vec4 shade(vec3 P, vec3 N)\n"
	"{\n"
	"  vec3 V = normalize(u_cameraPos - P);\n"
	"  vec3 c = u_matEmi.rgb;\n"
	"  for (int i = 0; i < 8; i++)\n"
	"  {\n"
	"    if (i >= u_lightCount) break;\n"
	"    vec3 Lv = u_lightPos[i] - P;\n"
	"    float d = length(Lv);\n"
	"    vec3 L = Lv / max(d, 1e-6);\n"
	"    float att = 1.0 / (1.0 + u_lightQuad[i] * d * d);\n"
	"    float nl = max(dot(N, L), 0.0);\n"
	"    vec3 term = u_lightAmb[i] * u_matAmb.rgb + nl * u_lightDif[i] * u_matDif.rgb;\n"
	"    if (nl > 0.0)\n"
	"    {\n"
	"      float nh = max(dot(N, normalize(L + V)), 0.0);\n"
	"      float s = (u_matShin > 0.0) ? pow(nh, u_matShin) : 1.0;\n"
	"      term += s * u_lightSpe[i] * u_matSpe.rgb;\n"
	"    }\n"
	"    c += att * term;\n"
	"  }\n"
	"  return vec4(clamp(c, 0.0, 1.0), u_matDif.a);\n"
	"}\n";

static const char * s_strVertexShader =
	"uniform mat4 u_viewProj;\n"
	"in vec3 a_position;\n"
	"in vec3 a_normal;\n"
	"in vec2 a_texCoord;\n"
	"in vec3 a_smoothNormal;\n"
	"out vec3 v_position;\n"
	"out vec3 v_normal;\n"
	"out vec2 v_texCoord;\n"
	"out vec4 v_colorFront;\n"
	"out vec4 v_colorBack;\n"
	"void main()\n"
	"{\n"
	"  v_position = a_position;\n"
	"  v_normal = (u_perPixel != 0) ? a_smoothNormal : a_normal;\n"
	"  v_texCoord = a_texCoord;\n"
	"  if (u_perPixel == 0)\n"
	"  {\n"
	"    v_colorFront = shade(a_position, a_normal);\n"
	"    v_colorBack = (u_twoSided != 0) ? shade(a_position, -a_normal) : v_colorFront;\n"
	"  }\n"
	"  else\n"
	"  {\n"
	"    v_colorFront = vec4(0.0);\n"
	"    v_colorBack = vec4(0.0);\n"
	"  }\n"
	"  gl_Position = u_viewProj * vec4(a_position, 1.0);\n"
	"}\n";

static const char * s_strFragmentShader =
	"uniform sampler2D u_texture;\n"
	"in vec3 v_position;\n"
	"in vec3 v_normal;\n"
	"in vec2 v_texCoord;\n"
	"in vec4 v_colorFront;\n"
	"in vec4 v_colorBack;\n"
	"out vec4 fragColor;\n"
	"void main()\n"
	"{\n"
	"  vec4 lit;\n"
	"  if (u_perPixel != 0)\n"
	"  {\n"
	"    vec3 N = normalize(v_normal);\n"
	"    if (!gl_FrontFacing && u_twoSided != 0) N = -N;\n"
	"    lit = shade(v_position, N);\n"
	"  }\n"
	"  else\n"
	"  {\n"
	"    lit = gl_FrontFacing ? v_colorFront : v_colorBack;\n"
	"  }\n"
	"  fragColor = texture(u_texture, v_texCoord) * lit;\n"	// GL_MODULATE
	"}\n";

static unsigned int CompileShader(GLenum type, const char * pBody)
{
	const char * pSources[3] = { s_strShaderHeader, s_strShadeFunction, pBody };

	unsigned int uShader = glCreateShader(type);
	glShaderSource(uShader, 3, pSources, NULL);
	glCompileShader(uShader);

	GLint iOk = 0;
	glGetShaderiv(uShader, GL_COMPILE_STATUS, &iOk);
	if (!iOk)
	{
		char strLog[2048] = {0};
		glGetShaderInfoLog(uShader, sizeof(strLog), NULL, strLog);
		CApp::WriteToLog(type == GL_VERTEX_SHADER ? "Vertex shader error:\n" : "Fragment shader error:\n");
		CApp::WriteToLog(strLog);
		glDeleteShader(uShader);
		return 0;
	}
	return uShader;
}

///////////////////////////////////////////////////////////////////////////////////////////////////

CDrawGL::CDrawGL()
: m_uProgram(0)
, m_uOpaqueVAO(0), m_uOpaqueVBO(0)
, m_uTransVAO(0), m_uTransVBO(0)
, m_vCameraPos(0.0f, 0.0f, 0.0f)
, m_bPerPixel(false)
, m_iBoundMaterial(-1)
{
	for (int i = 0; i < 16; i++) { m_fViewProj[i] = 0.0f; m_fView[i] = 0.0f; }
}

CDrawGL::~CDrawGL()
{
}

bool CDrawGL::CreateProgram()
{
	unsigned int uVS = CompileShader(GL_VERTEX_SHADER, s_strVertexShader);
	unsigned int uFS = CompileShader(GL_FRAGMENT_SHADER, s_strFragmentShader);
	if (!uVS || !uFS) return false;

	m_uProgram = glCreateProgram();
	glAttachShader(m_uProgram, uVS);
	glAttachShader(m_uProgram, uFS);
	glBindAttribLocation(m_uProgram, 0, "a_position");
	glBindAttribLocation(m_uProgram, 1, "a_normal");
	glBindAttribLocation(m_uProgram, 2, "a_texCoord");
	glBindAttribLocation(m_uProgram, 3, "a_smoothNormal");
	glLinkProgram(m_uProgram);
	glDeleteShader(uVS);
	glDeleteShader(uFS);

	GLint iOk = 0;
	glGetProgramiv(m_uProgram, GL_LINK_STATUS, &iOk);
	if (!iOk)
	{
		char strLog[2048] = {0};
		glGetProgramInfoLog(m_uProgram, sizeof(strLog), NULL, strLog);
		CApp::WriteToLog("Shader link error:\n");
		CApp::WriteToLog(strLog);
		return false;
	}

	m_locViewProj	= glGetUniformLocation(m_uProgram, "u_viewProj");
	m_locCameraPos	= glGetUniformLocation(m_uProgram, "u_cameraPos");
	m_locPerPixel	= glGetUniformLocation(m_uProgram, "u_perPixel");
	m_locTwoSided	= glGetUniformLocation(m_uProgram, "u_twoSided");
	m_locTexture	= glGetUniformLocation(m_uProgram, "u_texture");
	m_locLightCount	= glGetUniformLocation(m_uProgram, "u_lightCount");
	m_locLightPos	= glGetUniformLocation(m_uProgram, "u_lightPos");
	m_locLightAmb	= glGetUniformLocation(m_uProgram, "u_lightAmb");
	m_locLightDif	= glGetUniformLocation(m_uProgram, "u_lightDif");
	m_locLightSpe	= glGetUniformLocation(m_uProgram, "u_lightSpe");
	m_locLightQuad	= glGetUniformLocation(m_uProgram, "u_lightQuad");
	m_locMatAmb		= glGetUniformLocation(m_uProgram, "u_matAmb");
	m_locMatDif		= glGetUniformLocation(m_uProgram, "u_matDif");
	m_locMatSpe		= glGetUniformLocation(m_uProgram, "u_matSpe");
	m_locMatEmi		= glGetUniformLocation(m_uProgram, "u_matEmi");
	m_locMatShin	= glGetUniformLocation(m_uProgram, "u_matShin");
	return true;
}

static void SetupVertexLayout()
{
	const GLsizei stride = sizeof(float) * 11;
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (const void *)(0));
	glEnableVertexAttribArray(1);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (const void *)(3 * sizeof(float)));
	glEnableVertexAttribArray(2);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (const void *)(6 * sizeof(float)));
	glEnableVertexAttribArray(3);
	glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, stride, (const void *)(8 * sizeof(float)));
}

// material table entry for (material, sub-material, opaque/transparent), shared between objects
int CDrawGL::AddMaterial(CScene * pScene, int iMatRef, int iSubMat, bool bAlpha)
{
	SMaterialGL mat;
	if (iMatRef < 0)
	{
		mat.params = GetMaterialParams_NoName();
		mat.texture = g_iTexture[0];	// nofile.tga
	}
	else
	{
		CMaterial * pMat = pScene->GetMaterial(iMatRef);
		CMapDiffuse * pMap = (iSubMat >= 0) ? pMat->GetSubMaterial(iSubMat)->GetMapDiffuse() : pMat->GetMapDiffuse();
		mat.params = GetMaterialParams(pScene, iMatRef, iSubMat, bAlpha);
		mat.texture = g_iTexture[pMap->GetTextureIndex()];
	}
	m_Materials.push_back(mat);
	return (int)m_Materials.size() - 1;
}

// the three vertices of one face: current positions, flat face normal, texture coordinates,
// and the smooth normals from the level (rotated like the object if it is animated)
void CDrawGL::FillFace(CMesh * pMesh, int iGeom, int iFace, SVertexGL * pOut)
{
	CMeshFace meshFace = pMesh->GetMeshFace(iFace);
	CMeshTface meshTFace = pMesh->GetMeshTFaceList()->GetMeshTFace(iFace);

	CVertex v[3];
	for (int k = 0; k < 3; k++) v[k] = pMesh->GetVertex(meshFace.GetVertexIndex(k));

	// the original computed the same flat normal for all three vertices, every frame
	CMeshVertexNormal n = CalculateNormal(v[0], v[1], v[2]);

	bool bHasSmooth = iFace < pMesh->GetMeshNumNormals();
	CMeshFaceNormal faceNormals;
	if (bHasSmooth) faceNormals = pMesh->GetFaceNormal(iFace);
	bool bRotated = iGeom < (int)m_GeomRotated.size() && m_GeomRotated[iGeom];

	for (int k = 0; k < 3; k++)
	{
		// smooth normal; fall back to the flat one where the level's normal is missing
		// (NaN in the file) or points away from the face
		CVector s(n.x, n.y, n.z);
		if (bHasSmooth)
		{
			CMeshVertexNormal vn = faceNormals.GetVertNormal(k);
			CVector t(vn.x, vn.y, vn.z);
			if (bRotated) t = RotatePointAroundPoint_Matrix(t, CVector(0.0f, 0.0f, 0.0f), m_GeomRotation[iGeom]);
			if (t.x * n.x + t.y * n.y + t.z * n.z > 0.0f) s = t;
		}
		pOut[k].sx = s.x; pOut[k].sy = s.y; pOut[k].sz = s.z;

		CTextureUVW uvw = pMesh->GetMeshTVertList()->GetMeshTVert(meshTFace.GetTVertIndex(k));
		pOut[k].px = v[k].x; pOut[k].py = v[k].y; pOut[k].pz = v[k].z;
		pOut[k].nx = n.x;    pOut[k].ny = n.y;    pOut[k].nz = n.z;
		pOut[k].u = uvw.u;   pOut[k].v = uvw.v;
	}
}

bool CDrawGL::InitializeGL(CScene * pScene)
{
	glClearColor(0.0f, 0.0f, 0.0f, 0.0f);	// Black Background
	glDepthFunc(GL_LEQUAL);
	glEnable(GL_DEPTH_TEST);
	glDisable(GL_BLEND);
	glDepthMask(GL_TRUE);
	glEnable(GL_CULL_FACE);					// Remove Back Face

	if (!CreateProgram()) return false;

	m_GeomRotation.assign(pScene->GetGeomObjectCount(), CVector(0.0f, 0.0f, 0.0f));
	m_GeomRotated.assign(pScene->GetGeomObjectCount(), false);

	// Sort every face into the opaque batches or the transparent list,
	// using the same rules as the original renderer.
	// One material table entry per (material, sub-material, pass).
	std::vector<int> opaqueIndex, alphaIndex;	// [matRef * 1024 + sub + 1] -> material, built lazily
	const int iSubSlots = 1024;
	int iMatCount = (int)pScene->GetMaterialCount();
	opaqueIndex.assign((iMatCount + 1) * iSubSlots, -1);
	alphaIndex.assign((iMatCount + 1) * iSubSlots, -1);

	std::vector<SVertexGL> vertices;

	for (int iGeom = 0; iGeom < (int)pScene->GetGeomObjectCount(); iGeom++)
	{
		CGeomObject * pGeom = pScene->GetGeomObject(iGeom);
		CMesh * pMesh = pGeom->GetMesh();
		int iMatRef = pGeom->GetMaterialRef();
		int iNumSub = (iMatRef >= 0) ? pScene->GetMaterial(iMatRef)->GetNumSubMtls() : 0;

		// group this object's opaque faces by material
		std::vector< std::vector<int> > facesByMaterial;
		std::vector<int> materialOfGroup;

		for (int iFace = 0; iFace < pMesh->GetMeshNumFaces(); iFace++)
		{
			int iSub = -1;
			bool bTransparent = false;

			if (iMatRef >= 0)
			{
				CMaterial * pMat = pScene->GetMaterial(iMatRef);
				if (iNumSub > 0)
				{
					// 3ds Max wraps material IDs; the original indexed past the end here
					iSub = pMesh->GetMeshFace(iFace).GetMeshMtlID() % iNumSub;
					if (iSub >= iSubSlots - 1) iSub = iSubSlots - 2;
					bTransparent = pMat->GetSubMaterial(iSub)->GetMapDiffuse()->IsTransparent();
				}
				else
				{
					bTransparent = pMat->GetMapDiffuse()->IsTransparent();
				}
			}

			int iSlot = (iMatRef + 1) * iSubSlots + (iSub + 1);

			if (bTransparent)
			{
				if (alphaIndex[iSlot] < 0) alphaIndex[iSlot] = AddMaterial(pScene, iMatRef, iSub, true);
				STransparentFace tf;
				tf.geom = iGeom;
				tf.face = iFace;
				tf.material = alphaIndex[iSlot];
				tf.depth = 0.0f;
				m_TransFaces.push_back(tf);
				continue;
			}

			if (opaqueIndex[iSlot] < 0) opaqueIndex[iSlot] = AddMaterial(pScene, iMatRef, iSub, false);
			int iMaterial = opaqueIndex[iSlot];

			size_t g = 0;
			while (g < materialOfGroup.size() && materialOfGroup[g] != iMaterial) g++;
			if (g == materialOfGroup.size())
			{
				materialOfGroup.push_back(iMaterial);
				facesByMaterial.push_back(std::vector<int>());
			}
			facesByMaterial[g].push_back(iFace);
		}

		if (materialOfGroup.empty()) continue;

		SGeomDraw draw;
		draw.geom = iGeom;
		draw.animated = pGeom->IsAnimated();
		draw.first = (int)vertices.size();

		for (size_t g = 0; g < materialOfGroup.size(); g++)
		{
			SRange range;
			range.first = (int)vertices.size();
			range.count = (int)facesByMaterial[g].size() * 3;
			range.material = materialOfGroup[g];
			draw.ranges.push_back(range);

			for (size_t f = 0; f < facesByMaterial[g].size(); f++)
			{
				SVertexGL tri[3];
				FillFace(pMesh, iGeom, facesByMaterial[g][f], tri);
				vertices.push_back(tri[0]);
				vertices.push_back(tri[1]);
				vertices.push_back(tri[2]);
				draw.faces.push_back(facesByMaterial[g][f]);
			}
		}

		m_OpaqueGeoms.push_back(draw);
	}

	// opaque geometry: one buffer; animated objects rewrite their part every frame
	glGenVertexArrays(1, &m_uOpaqueVAO);
	glBindVertexArray(m_uOpaqueVAO);
	glGenBuffers(1, &m_uOpaqueVBO);
	glBindBuffer(GL_ARRAY_BUFFER, m_uOpaqueVBO);
	glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(SVertexGL), vertices.empty() ? NULL : &vertices[0], GL_DYNAMIC_DRAW);
	SetupVertexLayout();

	// transparent geometry: rebuilt in sorted order every frame
	m_TransVertices.resize(m_TransFaces.size() * 3);
	glGenVertexArrays(1, &m_uTransVAO);
	glBindVertexArray(m_uTransVAO);
	glGenBuffers(1, &m_uTransVBO);
	glBindBuffer(GL_ARRAY_BUFFER, m_uTransVBO);
	glBufferData(GL_ARRAY_BUFFER, m_TransVertices.size() * sizeof(SVertexGL), NULL, GL_STREAM_DRAW);
	SetupVertexLayout();

	glBindVertexArray(0);

	char strInfo[256];
	snprintf(strInfo, sizeof(strInfo), "Renderer: %d opaque vertices in %d objects, %d transparent faces, %d materials\n",
		(int)vertices.size(), (int)m_OpaqueGeoms.size(), (int)m_TransFaces.size(), (int)m_Materials.size());
	CApp::WriteToLog(strInfo);

	return true;
}

void CDrawGL::DeinitializeGL()
{
	glDeleteTextures(MAX_TEXTURES, &g_iTexture[0]);
	if (m_uOpaqueVBO) glDeleteBuffers(1, &m_uOpaqueVBO);
	if (m_uTransVBO) glDeleteBuffers(1, &m_uTransVBO);
	if (m_uOpaqueVAO) glDeleteVertexArrays(1, &m_uOpaqueVAO);
	if (m_uTransVAO) glDeleteVertexArrays(1, &m_uTransVAO);
	if (m_uProgram) glDeleteProgram(m_uProgram);
	m_uOpaqueVBO = m_uTransVBO = m_uOpaqueVAO = m_uTransVAO = m_uProgram = 0;
}

void CDrawGL::SetView(const float projection[16], const float view[16], const CVector &vCameraPos)
{
	float p[16], v[16];
	for (int i = 0; i < 16; i++) { p[i] = projection[i]; v[i] = view[i]; m_fView[i] = view[i]; }
	MatrixMatrixMult(p, v, m_fViewProj);
	m_vCameraPos = vCameraPos;
}

void CDrawGL::SetFrameUniforms(CScene * pScene, bool bTwoSided)
{
	glUseProgram(m_uProgram);
	glUniformMatrix4fv(m_locViewProj, 1, GL_FALSE, m_fViewProj);
	glUniform3f(m_locCameraPos, m_vCameraPos.x, m_vCameraPos.y, m_vCameraPos.z);
	glUniform1i(m_locPerPixel, m_bPerPixel ? 1 : 0);
	glUniform1i(m_locTwoSided, bTwoSided ? 1 : 0);
	glUniform1i(m_locTexture, 0);

	// lights at their current (possibly animated) positions
	std::vector<SLightParams> lights;
	GetLightParams(pScene, lights);

	float pos[MAX_LIGHTS * 3] = {0}, amb[MAX_LIGHTS * 3] = {0}, dif[MAX_LIGHTS * 3] = {0}, spe[MAX_LIGHTS * 3] = {0};
	float quad[MAX_LIGHTS] = {0};
	for (size_t i = 0; i < lights.size(); i++)
	{
		for (int k = 0; k < 3; k++)
		{
			pos[i * 3 + k] = lights[i].position[k];
			amb[i * 3 + k] = lights[i].ambient[k];
			dif[i * 3 + k] = lights[i].diffuse[k];
			spe[i * 3 + k] = lights[i].specular[k];
		}
		quad[i] = lights[i].quadratic;
	}
	glUniform1i(m_locLightCount, (int)lights.size());
	glUniform3fv(m_locLightPos, MAX_LIGHTS, pos);
	glUniform3fv(m_locLightAmb, MAX_LIGHTS, amb);
	glUniform3fv(m_locLightDif, MAX_LIGHTS, dif);
	glUniform3fv(m_locLightSpe, MAX_LIGHTS, spe);
	glUniform1fv(m_locLightQuad, MAX_LIGHTS, quad);

	glActiveTexture(GL_TEXTURE0);
	m_iBoundMaterial = -1;
}

void CDrawGL::SetMaterialUniforms(int iMaterial)
{
	if (iMaterial == m_iBoundMaterial) return;	// the material is the same as the previous one

	const SMaterialGL &m = m_Materials[iMaterial];
	glBindTexture(GL_TEXTURE_2D, m.texture);
	glUniform4fv(m_locMatAmb, 1, m.params.ambient);
	glUniform4fv(m_locMatDif, 1, m.params.diffuse);
	glUniform4fv(m_locMatSpe, 1, m.params.specular);
	glUniform4fv(m_locMatEmi, 1, m.params.emission);
	glUniform1f(m_locMatShin, m.params.shininess);
	m_iBoundMaterial = iMaterial;
}

void CDrawGL::DrawNonTransparentSurfaces(CScene * pScene)
{
	SetFrameUniforms(pScene, false);

	glBindVertexArray(m_uOpaqueVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_uOpaqueVBO);

	// re-upload the vertices of animated objects
	std::vector<SVertexGL> tmp;
	for (size_t i = 0; i < m_OpaqueGeoms.size(); i++)
	{
		const SGeomDraw &draw = m_OpaqueGeoms[i];
		if (!draw.animated) continue;

		CMesh * pMesh = pScene->GetGeomObject(draw.geom)->GetMesh();
		tmp.resize(draw.faces.size() * 3);
		for (size_t f = 0; f < draw.faces.size(); f++)
			FillFace(pMesh, draw.geom, draw.faces[f], &tmp[f * 3]);
		glBufferSubData(GL_ARRAY_BUFFER, draw.first * sizeof(SVertexGL), tmp.size() * sizeof(SVertexGL), &tmp[0]);
	}

	for (size_t i = 0; i < m_OpaqueGeoms.size(); i++)
	{
		const SGeomDraw &draw = m_OpaqueGeoms[i];
		for (size_t r = 0; r < draw.ranges.size(); r++)
		{
			SetMaterialUniforms(draw.ranges[r].material);
			glDrawArrays(GL_TRIANGLES, draw.ranges[r].first, draw.ranges[r].count);
		}
	}

	glBindVertexArray(0);
}

static bool FarthestFirst(const std::pair<float, int> &a, const std::pair<float, int> &b)
{
	return a.first < b.first;	// view space looks down -z: most negative = farthest
}

void CDrawGL::DrawTransparentSurfaces(CScene * pScene)
{
	int n = (int)m_TransFaces.size();
	if (n < 1) return;	// if no transparent polygons => exit

	// Sort by the view-space depth of each face centre, using the current vertices.
	// (The original used a transposed matrix without the camera translation, and
	// load-time positions, so its order was often wrong.)
	std::vector< std::pair<float, int> > order(n);
	for (int i = 0; i < n; i++)
	{
		const STransparentFace &tf = m_TransFaces[i];
		CMesh * pMesh = pScene->GetGeomObject(tf.geom)->GetMesh();
		CMeshFace face = pMesh->GetMeshFace(tf.face);
		float cx = 0.0f, cy = 0.0f, cz = 0.0f;
		for (int k = 0; k < 3; k++)
		{
			CVertex v = pMesh->GetVertex(face.GetVertexIndex(k));
			cx += v.x; cy += v.y; cz += v.z;
		}
		cx /= 3.0f; cy /= 3.0f; cz /= 3.0f;
		float zView = m_fView[2] * cx + m_fView[6] * cy + m_fView[10] * cz + m_fView[14];
		order[i] = std::make_pair(zView, i);
	}
	std::sort(order.begin(), order.end(), FarthestFirst);

	for (int i = 0; i < n; i++)
	{
		const STransparentFace &tf = m_TransFaces[order[i].second];
		FillFace(pScene->GetGeomObject(tf.geom)->GetMesh(), tf.geom, tf.face, &m_TransVertices[i * 3]);
	}

	glBindVertexArray(m_uTransVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_uTransVBO);
	glBufferSubData(GL_ARRAY_BUFFER, 0, m_TransVertices.size() * sizeof(SVertexGL), &m_TransVertices[0]);

	// same state as the original: two-sided lighting, no culling, no depth writes, alpha blending
	SetFrameUniforms(pScene, true);
	glDisable(GL_CULL_FACE);
	glDepthMask(GL_FALSE);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_BLEND);

	// draw runs of faces that share a material
	int iRunStart = 0;
	for (int i = 1; i <= n; i++)
	{
		int iMat = m_TransFaces[order[iRunStart].second].material;
		if (i == n || m_TransFaces[order[i].second].material != iMat)
		{
			SetMaterialUniforms(iMat);
			glDrawArrays(GL_TRIANGLES, iRunStart * 3, (i - iRunStart) * 3);
			iRunStart = i;
		}
	}

	glDepthMask(GL_TRUE);
	glEnable(GL_CULL_FACE);
	glDisable(GL_BLEND);
	glBindVertexArray(0);
}

void CDrawGL::AnimateObjects(CScene * pScene)
{
	std::vector<CAnimObject *> animObjects = pScene->GetAnimObjects();
	for (unsigned int i = 0; i < animObjects.size(); i++)
	{
		CAnimObject * pAnimObject = animObjects[i];

		if (pAnimObject->GetObjectType() == CAnimObject::eGeomObject)
		{
			int iGeom = pAnimObject->GetSceneObjIndex();
			CGeomObject * pGeomObject = pScene->GetGeomObject(iGeom);
			CMesh * pMesh = pGeomObject->GetMesh();
			pMesh->SetVertexList(pAnimObject->Animate(1.0f));

			// remember the rotation so the smooth normals turn with the object
			if (iGeom >= 0 && iGeom < (int)m_GeomRotated.size())
			{
				CVertex a = pAnimObject->GetRotationAngles();
				m_GeomRotation[iGeom] = CVector(a.x, a.y, a.z);
				m_GeomRotated[iGeom] = true;
			}
		}
		else
		{
			CLightObject * pLightObject = pScene->GetLightObject(pAnimObject->GetSceneObjIndex());
			pLightObject->SetTmPos(pAnimObject->Animate(1.0f)[0]);
		}
	}
}
