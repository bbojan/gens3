/* **********************************************************
 * Gens3 3D Engine - browser port addition (2026)
 *
 * This file is part of the Gens3 3D Engine port and is distributed
 * under the terms of version 2 of the GNU General Public License
 * (see LICENSE).
 * **********************************************************/

#include "common.h"
#include "Shotgun.h"
#include "Scene.h"
#include "GeomObject.h"
#include "Mesh.h"
#include "MeshFace.h"
#include "Vertex.h"

#include <algorithm>
#include <cmath>

// Tuning, in level units (the player is a sphere of radius 2.5 and walks 15 units/s)
const float CShotgun::BALL_RADIUS = 0.35f;
static const int	PELLETS_PER_BARREL	= 3;
static const float	MUZZLE_SPEED		= 40.0f;	// units/s
static const float	SPREAD				= 0.06f;	// about +-3.5 degrees
static const float	GRAVITY				= 30.0f;	// units/s^2 (balls are not affected by the camera's gravity)
static const float	RESTITUTION			= 0.6f;		// bounce: share of the normal speed kept
static const float	CONTACT_FRICTION	= 0.97f;	// tangential speed kept per contact substep
static const int	SUBSTEPS			= 4;		// per simulation step, so fast balls don't pass through walls
static const float	BALL_LIFETIME		= 20.0f;	// seconds
static const float	BALL_FADE			= 3.0f;		// last seconds of life: the light fades out
static const float	BALL_ATTENUATION	= 0.01f;	// quadratic: half brightness at 10 units
static const float	BALL_INTENSITY		= 2.0f;		// light colour scale (the level's textures are dark)
static const float	BARREL_DELAY		= 0.15f;	// seconds between the two barrels
static const float	RELOAD_TIME			= 0.9f;		// seconds after both barrels are fired
static const float	FLASH_TIME			= 0.07f;

static inline void	Sub(const float a[3], const float b[3], float r[3]) { r[0] = a[0] - b[0]; r[1] = a[1] - b[1]; r[2] = a[2] - b[2]; }
static inline float	Dot3(const float a[3], const float b[3]) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }
static inline void	Cross3(const float a[3], const float b[3], float r[3])
{
	r[0] = a[1] * b[2] - a[2] * b[1];
	r[1] = a[2] * b[0] - a[0] * b[2];
	r[2] = a[0] * b[1] - a[1] * b[0];
}

// closest point on triangle abc to p (Ericson, Real-Time Collision Detection 5.1.5)
static void ClosestPointOnTriangle(const float p[3], const float a[3], const float b[3], const float c[3], float out[3])
{
	float ab[3], ac[3], ap[3];
	Sub(b, a, ab); Sub(c, a, ac); Sub(p, a, ap);
	float d1 = Dot3(ab, ap), d2 = Dot3(ac, ap);
	if (d1 <= 0.0f && d2 <= 0.0f) { for (int i = 0; i < 3; i++) out[i] = a[i]; return; }

	float bp[3]; Sub(p, b, bp);
	float d3 = Dot3(ab, bp), d4 = Dot3(ac, bp);
	if (d3 >= 0.0f && d4 <= d3) { for (int i = 0; i < 3; i++) out[i] = b[i]; return; }

	float vc = d1 * d4 - d3 * d2;
	if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f)
	{
		float v = d1 / (d1 - d3);
		for (int i = 0; i < 3; i++) out[i] = a[i] + v * ab[i];
		return;
	}

	float cp[3]; Sub(p, c, cp);
	float d5 = Dot3(ab, cp), d6 = Dot3(ac, cp);
	if (d6 >= 0.0f && d5 <= d6) { for (int i = 0; i < 3; i++) out[i] = c[i]; return; }

	float vb = d5 * d2 - d1 * d6;
	if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f)
	{
		float w = d2 / (d2 - d6);
		for (int i = 0; i < 3; i++) out[i] = a[i] + w * ac[i];
		return;
	}

	float va = d3 * d6 - d5 * d4;
	if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)
	{
		float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
		for (int i = 0; i < 3; i++) out[i] = b[i] + w * (c[i] - b[i]);
		return;
	}

	float denom = 1.0f / (va + vb + vc);
	float v = vb * denom, w = vc * denom;
	for (int i = 0; i < 3; i++) out[i] = a[i] + ab[i] * v + ac[i] * w;
}

CShotgun::CShotgun()
: m_fCellSize(4.0f)
, m_iLoaded(2)
, m_fCooldown(0.0f)
, m_fRecoil(0.0f)
, m_fFlash(0.0f)
, m_uRandom(0x9E3779B9u)
{
	for (int i = 0; i < 3; i++) { m_fGridMin[i] = 0.0f; m_iGridDim[i] = 1; m_fFlashPos[i] = 0.0f; m_fFlashColor[i] = 0.0f; }
}

void CShotgun::Initialize(CScene * pScene)
{
	m_Triangles.clear();
	m_Grid.clear();
	m_uRandom ^= SDL_GetTicks() * 2654435761u;

	float lo[3] = { 1e30f, 1e30f, 1e30f }, hi[3] = { -1e30f, -1e30f, -1e30f };

	for (unsigned int g = 0; g < pScene->GetGeomObjectCount(); g++)
	{
		CGeomObject * pGeom = pScene->GetGeomObject(g);
		if (pGeom->IsAnimated()) continue;	// moving objects are not collided with
		CMesh * pMesh = pGeom->GetMesh();

		for (int f = 0; f < pMesh->GetMeshNumFaces(); f++)
		{
			CMeshFace face = pMesh->GetMeshFace(f);
			STriangle t;
			float * corners[3] = { t.a, t.b, t.c };
			for (int k = 0; k < 3; k++)
			{
				CVertex v = pMesh->GetVertex(face.GetVertexIndex(k));
				corners[k][0] = v.x; corners[k][1] = v.y; corners[k][2] = v.z;
			}
			float e1[3], e2[3];
			Sub(t.b, t.a, e1); Sub(t.c, t.a, e2);
			Cross3(e1, e2, t.n);
			float len = sqrt(Dot3(t.n, t.n));
			if (len < 1e-8f) continue;	// degenerate
			for (int i = 0; i < 3; i++) t.n[i] /= len;

			for (int k = 0; k < 3; k++)
				for (int i = 0; i < 3; i++)
				{
					if (corners[k][i] < lo[i]) lo[i] = corners[k][i];
					if (corners[k][i] > hi[i]) hi[i] = corners[k][i];
				}
			m_Triangles.push_back(t);
		}
	}

	if (m_Triangles.empty()) return;

	// uniform grid over the level, at most 64 cells per axis
	float fLargest = 0.0f;
	for (int i = 0; i < 3; i++) { lo[i] -= 1.0f; hi[i] += 1.0f; if (hi[i] - lo[i] > fLargest) fLargest = hi[i] - lo[i]; }
	m_fCellSize = 4.0f;
	if (fLargest / m_fCellSize > 64.0f) m_fCellSize = fLargest / 64.0f;
	for (int i = 0; i < 3; i++)
	{
		m_fGridMin[i] = lo[i];
		m_iGridDim[i] = (int)((hi[i] - lo[i]) / m_fCellSize) + 1;
	}
	m_Grid.assign(m_iGridDim[0] * m_iGridDim[1] * m_iGridDim[2], std::vector<int>());

	for (size_t t = 0; t < m_Triangles.size(); t++)
	{
		const STriangle &tri = m_Triangles[t];
		float tlo[3], thi[3];
		for (int i = 0; i < 3; i++)
		{
			tlo[i] = std::min(tri.a[i], std::min(tri.b[i], tri.c[i]));
			thi[i] = std::max(tri.a[i], std::max(tri.b[i], tri.c[i]));
		}
		int iMin[3], iMax[3];
		CellRange(tlo, thi, iMin, iMax);
		for (int z = iMin[2]; z <= iMax[2]; z++)
			for (int y = iMin[1]; y <= iMax[1]; y++)
				for (int x = iMin[0]; x <= iMax[0]; x++)
					m_Grid[(z * m_iGridDim[1] + y) * m_iGridDim[0] + x].push_back((int)t);
	}
}

void CShotgun::CellRange(const float lo[3], const float hi[3], int iMin[3], int iMax[3]) const
{
	for (int i = 0; i < 3; i++)
	{
		iMin[i] = (int)floor((lo[i] - m_fGridMin[i]) / m_fCellSize);
		iMax[i] = (int)floor((hi[i] - m_fGridMin[i]) / m_fCellSize);
		if (iMin[i] < 0) iMin[i] = 0;
		if (iMax[i] > m_iGridDim[i] - 1) iMax[i] = m_iGridDim[i] - 1;
	}
}

bool CShotgun::Fire(const float camPos[3], const float forward[3], const float right[3], const float up[3])
{
	if (m_iLoaded <= 0 || m_fCooldown > 0.0f) return false;

	// right barrel first, then left
	float fSide = (m_iLoaded == 2) ? 0.2f : -0.2f;
	m_iLoaded--;
	m_fCooldown = (m_iLoaded > 0) ? BARREL_DELAY : RELOAD_TIME;
	m_fRecoil = 1.0f;

	// start inside the player's collision sphere (radius 2.5), so balls never begin inside a wall
	float muzzle[3];
	for (int i = 0; i < 3; i++) muzzle[i] = camPos[i] + forward[i] * 1.2f + right[i] * fSide - up[i] * 0.4f;

	for (int p = 0; p < PELLETS_PER_BARREL; p++)
	{
		if ((int)m_Balls.size() >= MAX_BALLS) m_Balls.erase(m_Balls.begin());	// oldest goes

		SBall ball;
		float rx, ry;
		m_uRandom = m_uRandom * 1664525u + 1013904223u; rx = ((m_uRandom >> 8) / 16777216.0f * 2.0f - 1.0f) * SPREAD;
		m_uRandom = m_uRandom * 1664525u + 1013904223u; ry = ((m_uRandom >> 8) / 16777216.0f * 2.0f - 1.0f) * SPREAD;
		float dir[3];
		for (int i = 0; i < 3; i++) dir[i] = forward[i] + right[i] * rx + up[i] * ry;
		float len = sqrt(Dot3(dir, dir));
		for (int i = 0; i < 3; i++)
		{
			ball.pos[i] = muzzle[i];
			ball.vel[i] = dir[i] / len * MUZZLE_SPEED;
		}

		// random saturated colour (HSV with S = 0.8, V = 1)
		m_uRandom = m_uRandom * 1664525u + 1013904223u;
		float h = (m_uRandom >> 8) / 16777216.0f * 6.0f;
		int sector = (int)h;
		float f = h - sector, s = 0.8f;
		float pv = 1.0f - s, qv = 1.0f - s * f, tv = 1.0f - s * (1.0f - f);
		float rgb[6][3] = { {1, tv, pv}, {qv, 1, pv}, {pv, 1, tv}, {pv, qv, 1}, {tv, pv, 1}, {1, pv, qv} };
		for (int i = 0; i < 3; i++) ball.color[i] = rgb[sector % 6][i];

		ball.age = 0.0f;
		ball.brightness = 1.0f;
		m_Balls.push_back(ball);
	}

	for (int i = 0; i < 3; i++) m_fFlashPos[i] = muzzle[i] + forward[i] * 0.8f;
	m_fFlashColor[0] = 1.0f; m_fFlashColor[1] = 0.8f; m_fFlashColor[2] = 0.5f;
	m_fFlash = FLASH_TIME;
	return true;
}

void CShotgun::CollideBall(SBall &ball)
{
	if (m_Grid.empty()) return;

	const float r = BALL_RADIUS;
	float lo[3], hi[3];
	for (int i = 0; i < 3; i++) { lo[i] = ball.pos[i] - r; hi[i] = ball.pos[i] + r; }
	int iMin[3], iMax[3];
	CellRange(lo, hi, iMin, iMax);

	for (int z = iMin[2]; z <= iMax[2]; z++)
	for (int y = iMin[1]; y <= iMax[1]; y++)
	for (int x = iMin[0]; x <= iMax[0]; x++)
	{
		const std::vector<int> &cell = m_Grid[(z * m_iGridDim[1] + y) * m_iGridDim[0] + x];
		for (size_t k = 0; k < cell.size(); k++)
		{
			const STriangle &t = m_Triangles[cell[k]];
			float q[3], d[3];
			ClosestPointOnTriangle(ball.pos, t.a, t.b, t.c, q);
			Sub(ball.pos, q, d);
			float dist2 = Dot3(d, d);
			if (dist2 >= r * r) continue;

			float dist = sqrt(dist2);
			float n[3];
			if (dist > 1e-5f) { for (int i = 0; i < 3; i++) n[i] = d[i] / dist; }
			else { for (int i = 0; i < 3; i++) n[i] = t.n[i]; }

			// push out of the surface
			for (int i = 0; i < 3; i++) ball.pos[i] += n[i] * (r - dist);

			// bounce: reflect the normal part of the velocity, damp the tangential part
			float vn = Dot3(ball.vel, n);
			if (vn < 0.0f)
			{
				for (int i = 0; i < 3; i++)
				{
					float fNormal = vn * n[i];
					float fTangent = ball.vel[i] - fNormal;
					ball.vel[i] = fTangent * CONTACT_FRICTION - fNormal * RESTITUTION;
				}
			}
		}
	}
}

void CShotgun::Update(float fTimeStep)
{
	if (m_fCooldown > 0.0f)
	{
		m_fCooldown -= fTimeStep;
		if (m_fCooldown <= 0.0f)
		{
			m_fCooldown = 0.0f;
			if (m_iLoaded == 0) m_iLoaded = 2;	// reloaded
		}
	}
	m_fRecoil = std::max(0.0f, m_fRecoil - fTimeStep * 5.0f);
	m_fFlash = std::max(0.0f, m_fFlash - fTimeStep);

	float h = fTimeStep / SUBSTEPS;
	for (size_t b = 0; b < m_Balls.size(); )
	{
		SBall &ball = m_Balls[b];
		ball.age += fTimeStep;
		if (ball.age >= BALL_LIFETIME) { m_Balls.erase(m_Balls.begin() + b); continue; }
		ball.brightness = std::min(1.0f, (BALL_LIFETIME - ball.age) / BALL_FADE);

		for (int s = 0; s < SUBSTEPS; s++)
		{
			ball.vel[1] -= GRAVITY * h;
			for (int i = 0; i < 3; i++) ball.pos[i] += ball.vel[i] * h;
			CollideBall(ball);
		}

		// balls that leave the level (through a gap) are removed
		if (ball.pos[1] < m_fGridMin[1] - 50.0f) { m_Balls.erase(m_Balls.begin() + b); continue; }
		b++;
	}
}

void CShotgun::GetLights(std::vector<SLightParams> &lights) const
{
	for (size_t b = 0; b < m_Balls.size(); b++)
	{
		const SBall &ball = m_Balls[b];
		SLightParams l;
		for (int i = 0; i < 3; i++)
		{
			l.position[i] = ball.pos[i];
			l.ambient[i] = 0.0f;
			l.diffuse[i] = ball.color[i] * ball.brightness * BALL_INTENSITY;
			l.specular[i] = ball.color[i] * ball.brightness * 0.6f;
		}
		l.quadratic = BALL_ATTENUATION;
		lights.push_back(l);
	}

	if (m_fFlash > 0.0f)
	{
		float k = m_fFlash / FLASH_TIME * 1.5f;
		SLightParams l;
		for (int i = 0; i < 3; i++)
		{
			l.position[i] = m_fFlashPos[i];
			l.ambient[i] = 0.0f;
			l.diffuse[i] = m_fFlashColor[i] * k;
			l.specular[i] = m_fFlashColor[i] * k * 0.5f;
		}
		l.quadratic = 0.02f;
		lights.push_back(l);
	}
}
