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
#include "Lighting.h"
#include "Material.h"
#include "SubMaterial.h"
#include "LightObject.h"
#include "Scene.h"

static void Set4(float * dst, float a, float b, float c, float d) { dst[0] = a; dst[1] = b; dst[2] = c; dst[3] = d; }

// Same values as the original SetupMaterial / SetupSubMaterial (opaque) and
// SetupMaterialAlpha / SetupSubMaterialAlpha (transparent) functions:
//   specular = specular colour * SHINESTRENGTH * 100   (opaque)
//   specular = specular colour * SHINESTRENGTH         (transparent)
//   shininess = SHINE * 128, emission = SELFILLUM (grey), diffuse alpha = 1 - TRANSPARENCY
SMaterialParams GetMaterialParams(CScene * pScene, int iMatRef, int iSubMat, bool bAlpha)
{
	CColorRGB amb, dif, spe;
	float fShine, fShineStrength, fSelfIllum, fTransparency;

	CMaterial * pMat = pScene->GetMaterial(iMatRef);
	if (iSubMat >= 0)
	{
		CSubMaterial * pSub = pMat->GetSubMaterial(iSubMat);
		amb = pSub->GetMaterialAmbient();
		dif = pSub->GetMaterialDiffuse();
		spe = pSub->GetMaterialSpecular();
		fShine = pSub->GetMaterialShine();
		fShineStrength = pSub->GetMaterialShineStrength();
		fSelfIllum = pSub->GetMaterialSelfIllum();
		fTransparency = pSub->GetMaterialTransparency();
	}
	else
	{
		amb = pMat->GetMaterialAmbient();
		dif = pMat->GetMaterialDiffuse();
		spe = pMat->GetMaterialSpecular();
		fShine = pMat->GetMaterialShine();
		fShineStrength = pMat->GetMaterialShineStrength();
		fSelfIllum = pMat->GetMaterialSelfIllum();
		fTransparency = pMat->GetMaterialTransparency();
	}

	float fSpecLevel = bAlpha ? fShineStrength : fShineStrength * 100.0f;
	float fShininess = fShine * 128.0f;
	if (fShininess < 0.0f) fShininess = 0.0f;
	if (fShininess > 128.0f) fShininess = 128.0f;	// GL clamps GL_SHININESS to [0, 128]

	SMaterialParams p;
	Set4(p.ambient, amb.r, amb.g, amb.b, 1.0f);
	Set4(p.diffuse, dif.r, dif.g, dif.b, bAlpha ? 1.0f - fTransparency : 1.0f);
	Set4(p.specular, spe.r * fSpecLevel, spe.g * fSpecLevel, spe.b * fSpecLevel, 1.0f);
	Set4(p.emission, fSelfIllum, fSelfIllum, fSelfIllum, 1.0f);
	p.shininess = fShininess;
	return p;
}

// Same values as the original SetupMaterial_NoName (objects without a material)
SMaterialParams GetMaterialParams_NoName()
{
	SMaterialParams p;
	Set4(p.ambient, 0.33f, 0.33f, 0.33f, 1.0f);
	Set4(p.diffuse, 0.33f, 0.33f, 0.33f, 1.0f);
	Set4(p.specular, 0.33f, 0.33f, 0.33f, 1.0f);
	Set4(p.emission, 0.33f, 0.33f, 0.33f, 1.0f);
	p.shininess = 33.333f;
	return p;
}

// Same values as the original SetupLights / UpdateLights:
//   ambient = 10% of the light colour, diffuse = specular = light colour,
//   attenuation = 1 / (1 + d^2 / LIGHT_INTENS), global ambient = black
void GetLightParams(CScene * pScene, std::vector<SLightParams> &lights)
{
	lights.clear();

	for (unsigned int i = 0; i < pScene->GetLightObjectCount(); i++)
	{
		CLightObject * pLight = pScene->GetLightObject(i);
		if (!pLight->GetLightUseLight()) continue;	// the light is disabled
		if ((int)lights.size() >= MAX_LIGHTS) break;	// the original would overflow GL_Light[8] here

		CColorRGB c = pLight->GetLightColor();
		CVertex pos = pLight->GetTmPos();
		float fIntens = pLight->GetLightIntens();

		SLightParams l;
		l.position[0] = pos.x; l.position[1] = pos.y; l.position[2] = pos.z;
		l.ambient[0] = c.r * 0.1f; l.ambient[1] = c.g * 0.1f; l.ambient[2] = c.b * 0.1f;
		l.diffuse[0] = c.r; l.diffuse[1] = c.g; l.diffuse[2] = c.b;
		l.specular[0] = c.r; l.specular[1] = c.g; l.specular[2] = c.b;
		l.quadratic = (fIntens > 0.0f) ? 1.0f / fIntens : 1.0e6f;
		lights.push_back(l);
	}
}

CMeshVertexNormal CalculateNormal(CVertex v0, CVertex v1, CVertex v2)
{
	CVertex vVector1 = CVertex(v1.x - v0.x, v1.y - v0.y, v1.z - v0.z);
	CVertex vVector2 = CVertex(v2.x - v0.x, v2.y - v0.y, v2.z - v0.z);

	CMeshVertexNormal vNormal = CMeshVertexNormal(0, vVector1.y * vVector2.z - vVector1.z * vVector2.y,
							 vVector1.z * vVector2.x - vVector1.x * vVector2.z,
							 vVector1.x * vVector2.y - vVector1.y * vVector2.x);

	float modul = static_cast<float>(sqrt(vNormal.x * vNormal.x + vNormal.y * vNormal.y + vNormal.z * vNormal.z));

	if (modul > 0.0f)
	{
		vNormal.x /= modul;
		vNormal.y /= modul;
		vNormal.z /= modul;
	}
	else
	{
		// degenerate triangle (the original divided by zero here)
		vNormal.x = 0.0f; vNormal.y = 1.0f; vNormal.z = 0.0f;
	}

	return vNormal;
}
