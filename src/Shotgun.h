/* **********************************************************
 * Gens3 3D Engine - browser port addition (2026)
 *
 * This file is part of the Gens3 3D Engine port and is distributed
 * under the terms of version 2 of the GNU General Public License
 * (see LICENSE).
 * **********************************************************/

#pragma once

#include "Lighting.h"
#include <vector>

class CScene;

// A double-barrelled shotgun that fires glowing balls. Each ball is a coloured point
// light, falls with gravity and bounces off the level's static geometry.
class CShotgun
{
public:
	struct SBall
	{
		float	pos[3];
		float	vel[3];
		float	color[3];
		float	age;		// seconds since it was fired
		float	brightness;	// 1, fading to 0 at the end of its life
	};

	static const int	MAX_BALLS = 16;
	static const float	BALL_RADIUS;

	CShotgun();

	// collect the static (non-animated) triangles of the level into a grid, once
	void	Initialize(CScene * pScene);

	// fire the next barrel from the camera; returns false while reloading
	bool	Fire(const float camPos[3], const float forward[3], const float right[3], const float up[3]);

	// one fixed simulation step
	void	Update(float fTimeStep);

	// point lights for the renderer: one per ball, plus the muzzle flash right after a shot
	void	GetLights(std::vector<SLightParams> &lights) const;

	const std::vector<SBall> &	GetBalls() const { return m_Balls; }
	float	GetRecoil() const { return m_fRecoil; }	// 1 right after a shot, falling to 0
	int		GetLoadedShells() const { return m_iLoaded; }

private:
	struct STriangle
	{
		float	a[3], b[3], c[3];
		float	n[3];	// unit normal
	};

	void	CollideBall(SBall &ball);
	void	CellRange(const float lo[3], const float hi[3], int iMin[3], int iMax[3]) const;

	std::vector<SBall>				m_Balls;
	std::vector<STriangle>			m_Triangles;
	std::vector< std::vector<int> >	m_Grid;		// triangle indices per cell
	float	m_fGridMin[3];
	float	m_fCellSize;
	int		m_iGridDim[3];

	int		m_iLoaded;			// shells in the barrels (2 = both loaded)
	float	m_fCooldown;		// seconds until the next barrel can fire
	float	m_fRecoil;
	float	m_fFlash;			// muzzle flash time left
	float	m_fFlashPos[3];
	float	m_fFlashColor[3];
	unsigned int	m_uRandom;
};
