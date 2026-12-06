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
#define	MAX_SHADER_LIGHTS 24	// the level's lights (at most 8, as in the original) + extra lights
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
	"uniform vec3  u_lightPos[24];\n"
	"uniform vec3  u_lightAmb[24];\n"
	"uniform vec3  u_lightDif[24];\n"
	"uniform vec3  u_lightSpe[24];\n"
	"uniform float u_lightQuad[24];\n"
	"uniform vec4  u_matAmb;\n"
	"uniform vec4  u_matDif;\n"
	"uniform vec4  u_matSpe;\n"
	"uniform vec4  u_matEmi;\n"
	"uniform float u_matShin;\n"
	"vec4 shade(vec3 P, vec3 N)\n"
	"{\n"
	"  vec3 V = normalize(u_cameraPos - P);\n"
	"  vec3 c = u_matEmi.rgb;\n"
	"  for (int i = 0; i < 24; i++)\n"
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
	m_iGunMetalCount = 0;
	m_uDynVAO = m_uDynVBO = 0;
	m_iDynCapacity = 0;
	m_uWhiteTexture = 0;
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

	BuildExtraMeshes();

	// small buffer rewritten every frame for the balls and the gun
	m_iDynCapacity = 16 * (int)m_SphereMesh.size() + (int)m_GunMesh.size();
	glGenVertexArrays(1, &m_uDynVAO);
	glBindVertexArray(m_uDynVAO);
	glGenBuffers(1, &m_uDynVBO);
	glBindBuffer(GL_ARRAY_BUFFER, m_uDynVBO);
	glBufferData(GL_ARRAY_BUFFER, m_iDynCapacity * sizeof(SVertexGL), NULL, GL_STREAM_DRAW);
	SetupVertexLayout();

	// plain white texture for untextured objects (GL_MODULATE leaves the lit colour as is)
	unsigned char white[4] = { 255, 255, 255, 255 };
	glGenTextures(1, &m_uWhiteTexture);
	glBindTexture(GL_TEXTURE_2D, m_uWhiteTexture);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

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
	if (m_uDynVBO) glDeleteBuffers(1, &m_uDynVBO);
	if (m_uDynVAO) glDeleteVertexArrays(1, &m_uDynVAO);
	if (m_uWhiteTexture) glDeleteTextures(1, &m_uWhiteTexture);
	m_uDynVBO = m_uDynVAO = m_uWhiteTexture = 0;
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

	for (size_t i = 0; i < m_ExtraLights.size() && lights.size() < MAX_SHADER_LIGHTS; i++)
		lights.push_back(m_ExtraLights[i]);

	float pos[MAX_SHADER_LIGHTS * 3] = {0}, amb[MAX_SHADER_LIGHTS * 3] = {0}, dif[MAX_SHADER_LIGHTS * 3] = {0}, spe[MAX_SHADER_LIGHTS * 3] = {0};
	float quad[MAX_SHADER_LIGHTS] = {0};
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
	glUniform3fv(m_locLightPos, MAX_SHADER_LIGHTS, pos);
	glUniform3fv(m_locLightAmb, MAX_SHADER_LIGHTS, amb);
	glUniform3fv(m_locLightDif, MAX_SHADER_LIGHTS, dif);
	glUniform3fv(m_locLightSpe, MAX_SHADER_LIGHTS, spe);
	glUniform1fv(m_locLightQuad, MAX_SHADER_LIGHTS, quad);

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

///////////////////////////////////////////////////////////////////////////////////////////////////
// Shotgun: balls and gun (port addition)

void CDrawGL::SetMaterialDirect(const SMaterialParams &params, unsigned int uTexture)
{
	glBindTexture(GL_TEXTURE_2D, uTexture);
	glUniform4fv(m_locMatAmb, 1, params.ambient);
	glUniform4fv(m_locMatDif, 1, params.diffuse);
	glUniform4fv(m_locMatSpe, 1, params.specular);
	glUniform4fv(m_locMatEmi, 1, params.emission);
	glUniform1f(m_locMatShin, params.shininess);
	m_iBoundMaterial = -1;	// the next scene material must be set again
}

// vertex with the same flat and smooth normal (the extra meshes have no facets to keep)
static CDrawGL::SVertexGL MakeVertex(float px, float py, float pz, float nx, float ny, float nz)
{
	CDrawGL::SVertexGL v;
	v.px = px; v.py = py; v.pz = pz;
	v.nx = nx; v.ny = ny; v.nz = nz;
	v.sx = nx; v.sy = ny; v.sz = nz;
	v.u = 0.0f; v.v = 0.0f;
	return v;
}

static void AddQuad(std::vector<CDrawGL::SVertexGL> &out, const float a[3], const float b[3], const float c[3], const float d[3], const float n[3])
{
	const float * corners[6] = { a, b, c, a, c, d };
	for (int i = 0; i < 6; i++) out.push_back(MakeVertex(corners[i][0], corners[i][1], corners[i][2], n[0], n[1], n[2]));
}

static void AddBox(std::vector<CDrawGL::SVertexGL> &out, float x0, float y0, float z0, float x1, float y1, float z1)
{
	float p[8][3] = {
		{x0, y0, z0}, {x1, y0, z0}, {x1, y1, z0}, {x0, y1, z0},
		{x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1} };
	float nx0[3] = {-1, 0, 0}, nx1[3] = {1, 0, 0}, ny0[3] = {0, -1, 0}, ny1[3] = {0, 1, 0}, nz0[3] = {0, 0, -1}, nz1[3] = {0, 0, 1};
	// counter-clockwise seen from outside
	AddQuad(out, p[0], p[3], p[2], p[1], nz0);
	AddQuad(out, p[4], p[5], p[6], p[7], nz1);
	AddQuad(out, p[0], p[4], p[7], p[3], nx0);
	AddQuad(out, p[1], p[2], p[6], p[5], nx1);
	AddQuad(out, p[0], p[1], p[5], p[4], ny0);
	AddQuad(out, p[3], p[7], p[6], p[2], ny1);
}

// tube along +z with an open front end (dark bore seen from the front comes from the cap ring)
static void AddBarrel(std::vector<CDrawGL::SVertexGL> &out, float cx, float cy, float r, float z0, float z1)
{
	const int seg = 16;
	for (int i = 0; i < seg; i++)
	{
		float a0 = 2.0f * PI * i / seg, a1 = 2.0f * PI * (i + 1) / seg;
		float c0 = cos(a0), s0 = sin(a0), c1 = cos(a1), s1 = sin(a1);
		CDrawGL::SVertexGL v[4] = {
			MakeVertex(cx + r * c0, cy + r * s0, z0, c0, s0, 0), MakeVertex(cx + r * c1, cy + r * s1, z0, c1, s1, 0),
			MakeVertex(cx + r * c1, cy + r * s1, z1, c1, s1, 0), MakeVertex(cx + r * c0, cy + r * s0, z1, c0, s0, 0) };
		out.push_back(v[0]); out.push_back(v[1]); out.push_back(v[2]);
		out.push_back(v[0]); out.push_back(v[2]); out.push_back(v[3]);

		// front ring (muzzle), inner radius 60%
		float ri = r * 0.6f;
		CDrawGL::SVertexGL f[4] = {
			MakeVertex(cx + r * c0, cy + r * s0, z1, 0, 0, 1), MakeVertex(cx + r * c1, cy + r * s1, z1, 0, 0, 1),
			MakeVertex(cx + ri * c1, cy + ri * s1, z1, 0, 0, 1), MakeVertex(cx + ri * c0, cy + ri * s0, z1, 0, 0, 1) };
		out.push_back(f[0]); out.push_back(f[1]); out.push_back(f[2]);
		out.push_back(f[0]); out.push_back(f[2]); out.push_back(f[3]);
	}
}

void CDrawGL::BuildExtraMeshes()
{
	// unit sphere
	m_SphereMesh.clear();
	const int rings = 8, segs = 12;
	for (int r = 0; r < rings; r++)
	{
		float t0 = PI * r / rings, t1 = PI * (r + 1) / rings;
		for (int s = 0; s < segs; s++)
		{
			float p0 = 2.0f * PI * s / segs, p1 = 2.0f * PI * (s + 1) / segs;
			float q[4][3] = {
				{ sin(t0) * cos(p0), cos(t0), sin(t0) * sin(p0) }, { sin(t1) * cos(p0), cos(t1), sin(t1) * sin(p0) },
				{ sin(t1) * cos(p1), cos(t1), sin(t1) * sin(p1) }, { sin(t0) * cos(p1), cos(t0), sin(t0) * sin(p1) } };
			int idx[6] = { 0, 2, 1, 0, 3, 2 };
			for (int k = 0; k < 6; k++)
				m_SphereMesh.push_back(MakeVertex(q[idx[k]][0], q[idx[k]][1], q[idx[k]][2], q[idx[k]][0], q[idx[k]][1], q[idx[k]][2]));
		}
	}

	// double-barrelled shotgun: two barrels side by side on a receiver (metal), wooden forend
	m_GunMesh.clear();
	AddBarrel(m_GunMesh,  0.07f, 0.0f, 0.065f, -0.1f, 2.0f);
	AddBarrel(m_GunMesh, -0.07f, 0.0f, 0.065f, -0.1f, 2.0f);
	AddBox(m_GunMesh, -0.015f, 0.045f, 0.1f, 0.015f, 0.075f, 2.0f);		// rib between the barrels
	AddBox(m_GunMesh, -0.15f, -0.12f, -0.5f, 0.15f, 0.08f, 0.0f);		// receiver
	m_iGunMetalCount = (int)m_GunMesh.size();
	AddBox(m_GunMesh, -0.12f, -0.16f, 0.15f, 0.12f, -0.05f, 1.1f);		// forend (wood)
}

void CDrawGL::DrawDynamic(const std::vector<SVertexGL> &vertices, int iFirst, int iCount)
{
	glDrawArrays(GL_TRIANGLES, iFirst, iCount);
	(void)vertices;
}

void CDrawGL::DrawBalls(CScene * pScene, const std::vector<SBallGL> &balls)
{
	if (balls.empty() || !m_uDynVAO) return;
	int n = std::min((int)balls.size(), 16);
	int per = (int)m_SphereMesh.size();

	m_DynVertices.resize(n * per);
	for (int b = 0; b < n; b++)
	{
		const SBallGL &ball = balls[b];
		for (int i = 0; i < per; i++)
		{
			SVertexGL v = m_SphereMesh[i];
			v.px = ball.pos[0] + v.nx * ball.radius;
			v.py = ball.pos[1] + v.ny * ball.radius;
			v.pz = ball.pos[2] + v.nz * ball.radius;
			m_DynVertices[b * per + i] = v;
		}
	}

	SetFrameUniforms(pScene, false);
	glBindVertexArray(m_uDynVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_uDynVBO);
	glBufferSubData(GL_ARRAY_BUFFER, 0, m_DynVertices.size() * sizeof(SVertexGL), &m_DynVertices[0]);

	glDisable(GL_CULL_FACE);
	for (int b = 0; b < n; b++)
	{
		// the ball is its own light: draw it with its colour as emission, nothing else
		SMaterialParams mat;
		for (int i = 0; i < 4; i++) { mat.ambient[i] = 0.0f; mat.diffuse[i] = 0.0f; mat.specular[i] = 0.0f; }
		mat.diffuse[3] = 1.0f;
		for (int i = 0; i < 3; i++) mat.emission[i] = 0.25f + 0.75f * balls[b].color[i];
		mat.emission[3] = 1.0f;
		mat.shininess = 0.0f;
		SetMaterialDirect(mat, m_uWhiteTexture);
		DrawDynamic(m_DynVertices, b * per, per);
	}
	glEnable(GL_CULL_FACE);
	glBindVertexArray(0);
}

void CDrawGL::DrawGun(CScene * pScene, const CVector &vPos, const CVector &vForward, const CVector &vRight, const CVector &vUp, float fRecoil)
{
	if (!m_uDynVAO || m_GunMesh.empty()) return;

	// gun origin in camera space (right, up, forward); recoil kicks it back and up
	const float fScale = 0.75f;
	float ox = 0.48f, oy = -0.5f + 0.06f * fRecoil, oz = 1.45f - 0.3f * fRecoil;
	float fPitch = 0.12f * fRecoil;	// radians, muzzle up
	float cp = cos(fPitch), sp = sin(fPitch);

	m_DynVertices.resize(m_GunMesh.size());
	for (size_t i = 0; i < m_GunMesh.size(); i++)
	{
		SVertexGL v = m_GunMesh[i];
		// pitch around the x axis, then place in front of the camera
		v.px *= fScale; v.py *= fScale; v.pz *= fScale;
		float y = v.py * cp + v.pz * sp, z = -v.py * sp + v.pz * cp;
		float ny = v.ny * cp + v.nz * sp, nz = -v.ny * sp + v.nz * cp;
		float lx = v.px + ox, ly = y + oy, lz = z + oz;
		v.px = vPos.x + vRight.x * lx + vUp.x * ly + vForward.x * lz;
		v.py = vPos.y + vRight.y * lx + vUp.y * ly + vForward.y * lz;
		v.pz = vPos.z + vRight.z * lx + vUp.z * ly + vForward.z * lz;
		float wx = vRight.x * v.nx + vUp.x * ny + vForward.x * nz;
		float wy = vRight.y * v.nx + vUp.y * ny + vForward.y * nz;
		float wz = vRight.z * v.nx + vUp.z * ny + vForward.z * nz;
		v.nx = v.sx = wx; v.ny = v.sy = wy; v.nz = v.sz = wz;
		m_DynVertices[i] = v;
	}

	// drawn over the world, so it never sinks into a wall; gun space (right, up, forward)
	// is mirrored compared with the world, which flips the winding, so no culling here
	glClear(GL_DEPTH_BUFFER_BIT);
	glDisable(GL_CULL_FACE);
	SetFrameUniforms(pScene, false);
	glBindVertexArray(m_uDynVAO);
	glBindBuffer(GL_ARRAY_BUFFER, m_uDynVBO);
	glBufferSubData(GL_ARRAY_BUFFER, 0, m_DynVertices.size() * sizeof(SVertexGL), &m_DynVertices[0]);

	SMaterialParams metal;
	float metalAmb[4] = { 0.25f, 0.27f, 0.30f, 1.0f }, metalDif[4] = { 0.30f, 0.32f, 0.36f, 1.0f }, metalSpe[4] = { 0.9f, 0.9f, 0.9f, 1.0f };
	for (int i = 0; i < 4; i++) { metal.ambient[i] = metalAmb[i]; metal.diffuse[i] = metalDif[i]; metal.specular[i] = metalSpe[i]; metal.emission[i] = (i < 3) ? 0.03f : 1.0f; }
	metal.shininess = 60.0f;
	SetMaterialDirect(metal, m_uWhiteTexture);
	DrawDynamic(m_DynVertices, 0, m_iGunMetalCount);

	SMaterialParams wood;
	float woodAmb[4] = { 0.30f, 0.17f, 0.08f, 1.0f }, woodDif[4] = { 0.50f, 0.28f, 0.12f, 1.0f }, woodSpe[4] = { 0.15f, 0.12f, 0.1f, 1.0f };
	for (int i = 0; i < 4; i++) { wood.ambient[i] = woodAmb[i]; wood.diffuse[i] = woodDif[i]; wood.specular[i] = woodSpe[i]; wood.emission[i] = (i < 3) ? 0.03f : 1.0f; }
	wood.shininess = 10.0f;
	SetMaterialDirect(wood, m_uWhiteTexture);
	DrawDynamic(m_DynVertices, m_iGunMetalCount, (int)m_GunMesh.size() - m_iGunMetalCount);

	glEnable(GL_CULL_FACE);
	glBindVertexArray(0);
}
