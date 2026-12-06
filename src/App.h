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
#include "Scene.h"
#include "Camera.h"
#include "DrawGL.h"
#include "Shotgun.h"

class CApp
{
public:
        CApp();

        int OnExecute();
        bool OnInit();
        void OnEvent(SDL_Event* pEvent);
        void OnFrame();
        void OnSimulate(float fTimeStep);
        void OnRender();
        void OnCleanup();

static  void WriteToLog(const char * pString);
static  CApp * GetInstance() { return s_pInstance; }

        // touch controls (called from the web page)
        void OnTouchMove(float fForward, float fStrafe);
        void OnTouchLook(int iDeltaX, int iDeltaY);
        void OnTouchJump(bool bHeld);
        void OnTrigger(bool bHeld);	// fire button: mouse, key or touch
        void TogglePerPixelLighting();	// F6: original / enhanced lighting
        bool IsPerPixelLighting() const { return m_DrawGL.IsPerPixelLighting(); }

private:
	void CalculateFrameRate();

	// OpenGL specific functions
	void ReshapeGL(int width, int height);
	bool CreateWindowGL(int width, int height);
	void ToggleFullScreen();

static  void MainLoopCallback();

private:
	CScene *	m_pScene;
	CDrawGL		m_DrawGL;
	CCamera		m_Camera;
	CShotgun	m_Shotgun;
	bool		m_bTriggerHeld;		// fire while held (as fast as the barrels allow)
	bool		m_bFireLatched;		// a press that hasn't fired yet (short clicks between steps)

	bool	        m_bRunning;

	SDL_Window *	m_pWindow;
	SDL_GLContext	m_glContext;

	const Uint8 *	m_pKeys;
	int             m_iMouseRelX;	// mouse motion accumulated since the last frame
	int             m_iMouseRelY;

	float           m_fProjection[16];
	float 	        m_fFrameInterval;
	float           m_fAccumulator;	// time not yet consumed by fixed simulation steps
	Uint32          m_uLastTicks;
	Uint32          m_uStartTicks;

static  FILE *      m_logFile;
static  CApp *      s_pInstance;
};
