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


#include "App.h"
#include "LoaderASE.h"
#include "3DMath.h"
#include "ImageGL.h"

///////////////////////////////////////////////////////////////////////////////////////////////////

// some engine parameters
// FIXME: this should be put in a config file!

const char *	appTitle        = "Gens3 v0.5.5 beta";
const char *	pWorldFile      = "maps/map00.ase";
const char *    logFile         = "gens3.log";
int             Xres            = 640;
int             Yres            = 480;
const float 	Fov             = 67.5f;
const float 	zNear           = 1.0f;
const float 	zFar            = 20000.0f;
const char  	zBufDepth       = 24;
const char  	StencilBufDepth	= 0;
bool	        bFullScreen     = false;

// The original engine ran its game logic once per frame and capped the frame rate
// at ~33 FPS with a 30 ms busy-wait. Movement, gravity and animations were tuned for that,
// so the simulation now runs in fixed 30 ms steps, independent of the display refresh rate.
const float     SimTimeStep     = 0.030f;
const float     MaxFrameTime    = 0.25f;	// don't try to catch up more than this after a stall

///////////////////////////////////////////////////////////////////////////////////////////////////

FILE * CApp::m_logFile = NULL;
CApp * CApp::s_pInstance = NULL;

#ifndef __EMSCRIPTEN__
// Debug aid: GENS3_SCREENSHOT=<file.ppm> renders ~2 s without grabbing the mouse,
// saves the last frame as a PPM image and quits (used to check rendering headlessly).
static const char * g_pScreenshotFile = NULL;
static Uint32 g_uScreenshotMs = 2000;	// GENS3_SCREENSHOT_MS
static bool g_bAutoFire = false;		// GENS3_FIRE=1: hold the trigger for the first 1.2 s
static bool g_bHideGun = false;			// GENS3_NOGUN=1: don't draw the gun (screenshots of the level)

static void SaveScreenshotPPM(const char * pFile, int w, int h)
{
	unsigned char * pPixels = new unsigned char[w * h * 3];
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pPixels);
	FILE * f = fopen(pFile, "wb");
	if (f)
	{
		fprintf(f, "P6\n%d %d\n255\n", w, h);
		for (int y = h - 1; y >= 0; y--) fwrite(&pPixels[y * w * 3], 1, w * 3, f);
		fclose(f);
	}
	delete[] pPixels;
}
#endif

CApp::CApp()
{
	m_pScene = NULL;
	m_bRunning = true;
	m_pWindow = NULL;
	m_glContext = NULL;
	m_pKeys = NULL;
	m_iMouseRelX = 0;
	m_iMouseRelY = 0;
	m_fFrameInterval = 0.0f;
	m_bTriggerHeld = false;
	m_bFireLatched = false;
	m_fAccumulator = 0.0f;
	m_uLastTicks = 0;
	m_uStartTicks = 0;
}

void CApp::WriteToLog(const char * pString)
{
	if (m_logFile != NULL)
	{
		fprintf(m_logFile, "%s", pString);
		fflush(m_logFile);
	}

	// also echo to stdout (the browser console in the web build)
	fprintf(stdout, "%s", pString);
	fflush(stdout);
}

bool CApp::OnInit()
{
	WriteToLog(appTitle);
	WriteToLog("\nCopyright 2011, Dimitar Vangelovski\n");
	WriteToLog("\nInitializing engine...\n");

	// touch is handled by the page's own controls; don't turn touches into mouse clicks
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");

	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) < 0)
	{
		WriteToLog("SDL failed to initialize!!\n");
		WriteToLog(SDL_GetError());
		return false;
	}

	if (!CreateWindowGL(Xres, Yres))
	{
		WriteToLog("Failed to create OpenGL window!!\n");
		return false;
	}

	WriteToLog("Loading 3D world...\n");

	// Load the 3D world data
	CLoaderASE loader;
	loader.OpenFile(pWorldFile);
	loader.ParseFile();
	loader.CloseFile();
	m_pScene = loader.GetScene();

	WriteToLog("Loading textures...\n");

	// Load all the textures used in the world
	CImageGL theImage;
	if (!theImage.LoadGLTextures(m_pScene))
	{
		WriteToLog("Failed to load textures!!\n");
		return false;
	}

	WriteToLog("Initializing OpenGL...\n");

	// Initialize OpenGL
	m_Shotgun.Initialize(m_pScene);

	if (!m_DrawGL.InitializeGL(m_pScene))
	{
		WriteToLog("Failed to initialize OpenGL!!\n");
		return false;
	}

	WriteToLog("Final setup...\n");

	m_pKeys = SDL_GetKeyboardState(NULL);

	m_Camera.SetPositionVector(10.0f, 0.0f, 10.0f);
	m_Camera.SetViewVector(0.0f, 0.0f, 10.0f);
	m_Camera.SetUpVector(0, 1, 0);
	m_Camera.Update(0, 0, NULL, 0.0f);

	SDL_SetWindowTitle(m_pWindow, appTitle);

	// capture the mouse for mouse-look (in the browser this asks for pointer lock on the next click)
#ifndef __EMSCRIPTEN__
	// more debug aids for screenshots: GENS3_LIGHTING=enhanced starts in enhanced lighting;
	// GENS3_CAMERA="px py pz vx vy vz" places the camera (position, look-at point) with no-clip on
	if (getenv("GENS3_LIGHTING") && std::string(getenv("GENS3_LIGHTING")) == "enhanced")
		m_DrawGL.TogglePerPixelLighting();
	if (getenv("GENS3_CAMERA"))
	{
		float c[6];
		if (sscanf(getenv("GENS3_CAMERA"), "%f %f %f %f %f %f", &c[0], &c[1], &c[2], &c[3], &c[4], &c[5]) == 6)
		{
			m_Camera.SetPositionVector(c[0], c[1], c[2]);
			m_Camera.SetViewVector(c[3], c[4], c[5]);
			m_Camera.Update(0, 0, NULL, 0.0f);
			CCamera::SetNoClip(true);
		}
	}
	if (getenv("GENS3_SCREENSHOT_MS")) g_uScreenshotMs = (Uint32)atoi(getenv("GENS3_SCREENSHOT_MS"));
	g_bAutoFire = getenv("GENS3_FIRE") != NULL;
	g_bHideGun = getenv("GENS3_NOGUN") != NULL;
	g_pScreenshotFile = getenv("GENS3_SCREENSHOT");
	if (!g_pScreenshotFile)
#endif
	SDL_SetRelativeMouseMode(SDL_TRUE);

	m_uLastTicks = SDL_GetTicks();
	m_uStartTicks = m_uLastTicks;

	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Touch controls. The web page (web/shell.html) detects touch devices, draws a move
// joystick, a look area and a jump button, and calls these functions.

static float Clamp1(float f) { return f < -1.0f ? -1.0f : (f > 1.0f ? 1.0f : f); }

void CApp::OnTouchMove(float fForward, float fStrafe)
{
	m_Camera.SetAnalogMove(Clamp1(fForward), Clamp1(fStrafe));
}

void CApp::OnTouchLook(int iDeltaX, int iDeltaY)
{
	m_iMouseRelX += iDeltaX;	// handled exactly like relative mouse motion
	m_iMouseRelY += iDeltaY;
}

void CApp::OnTouchJump(bool bHeld)
{
	m_Camera.SetJumpHeld(bHeld);
}

void CApp::OnTrigger(bool bHeld)
{
	if (bHeld && !m_bTriggerHeld) m_bFireLatched = true;
	m_bTriggerHeld = bHeld;
}

#ifdef __EMSCRIPTEN__
extern "C" {
EMSCRIPTEN_KEEPALIVE void gens3_touch_move(float fForward, float fStrafe)
{
	if (CApp::GetInstance()) CApp::GetInstance()->OnTouchMove(fForward, fStrafe);
}
EMSCRIPTEN_KEEPALIVE void gens3_touch_look(int iDeltaX, int iDeltaY)
{
	if (CApp::GetInstance()) CApp::GetInstance()->OnTouchLook(iDeltaX, iDeltaY);
}
EMSCRIPTEN_KEEPALIVE void gens3_touch_jump(int iHeld)
{
	if (CApp::GetInstance()) CApp::GetInstance()->OnTouchJump(iHeld != 0);
}
// shotgun trigger (the page's FIRE button): 1 = pressed, 0 = released
EMSCRIPTEN_KEEPALIVE void gens3_fire(int iHeld)
{
	if (CApp::GetInstance()) CApp::GetInstance()->OnTrigger(iHeld != 0);
}
// invert vertical look (same setting as F5), for the page's touch button / saved preference
EMSCRIPTEN_KEEPALIVE void gens3_set_invert_y(int iInvert)
{
	CCamera::SetInvertMouse(iInvert != 0);
}
EMSCRIPTEN_KEEPALIVE int gens3_get_invert_y()
{
	return CCamera::IsInvertMouse() ? 1 : 0;
}
// per-vertex (original) / per-pixel lighting, same as F6
EMSCRIPTEN_KEEPALIVE void gens3_toggle_lighting()
{
	if (CApp::GetInstance()) CApp::GetInstance()->TogglePerPixelLighting();
}
EMSCRIPTEN_KEEPALIVE int gens3_get_lighting()
{
	return (CApp::GetInstance() && CApp::GetInstance()->IsPerPixelLighting()) ? 1 : 0;
}
// no-clip (fly through walls, no gravity), same setting as F8
EMSCRIPTEN_KEEPALIVE void gens3_set_noclip(int iOn)
{
	CCamera::SetNoClip(iOn != 0);
}
EMSCRIPTEN_KEEPALIVE int gens3_get_noclip()
{
	return CCamera::IsNoClip() ? 1 : 0;
}
}
#endif

void CApp::TogglePerPixelLighting()
{
	m_DrawGL.TogglePerPixelLighting();
	bool bEnhanced = m_DrawGL.IsPerPixelLighting();
	WriteToLog(bEnhanced ? "Lighting: enhanced (per-pixel, smooth normals)\n" : "Lighting: original (per-vertex, flat)\n");

	// show the mode in the window title right away (the FPS update keeps it there)
	std::string strTitle(appTitle);
	strTitle += bEnhanced ? "   Lighting: Enhanced" : "   Lighting: Original";
	SDL_SetWindowTitle(m_pWindow, strTitle.c_str());
}

void CApp::ToggleFullScreen()
{
	bFullScreen = !bFullScreen;
	SDL_SetWindowFullscreen(m_pWindow, bFullScreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

void CApp::OnEvent(SDL_Event* pEvent)
{
	switch (pEvent->type)
	{
		case SDL_QUIT:
		{
			m_bRunning = false;
			break;
		}

		case SDL_WINDOWEVENT:
		{
			if (pEvent->window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
			{
				int w, h;
				SDL_GL_GetDrawableSize(m_pWindow, &w, &h);
				ReshapeGL(w, h);
			}
			break;
		}

		case SDL_MOUSEMOTION:
		{
			if (SDL_GetRelativeMouseMode())
			{
				m_iMouseRelX += pEvent->motion.xrel;
				m_iMouseRelY += pEvent->motion.yrel;
			}
			break;
		}

		case SDL_MOUSEBUTTONDOWN:
		{
			// re-capture the mouse after it was released (e.g. Esc in the browser);
			// that click doesn't fire
			if (!SDL_GetRelativeMouseMode())
				SDL_SetRelativeMouseMode(SDL_TRUE);
			else if (pEvent->button.button == SDL_BUTTON_LEFT)
				OnTrigger(true);
			break;
		}

		case SDL_MOUSEBUTTONUP:
		{
			if (pEvent->button.button == SDL_BUTTON_LEFT)
				OnTrigger(false);
			break;
		}

		case SDL_KEYDOWN:
		{
			if (pEvent->key.repeat) break;

			switch (pEvent->key.keysym.sym)
			{
#ifndef __EMSCRIPTEN__
				// a web page can't quit; in the browser Esc releases the mouse instead
				case SDLK_ESCAPE:
					m_bRunning = false;
					break;
#endif
				case SDLK_F12:		// toggle fullscreen mode
					ToggleFullScreen();
					break;

				case SDLK_F6:		// toggle original (per-vertex, flat) / enhanced (per-pixel, smooth) lighting
					TogglePerPixelLighting();
					break;
			}
			break;
		}
	}
}

// Perspective and viewport calculation
void CApp::ReshapeGL(int width, int height)
{
	if (height == 0) height = 1;

	glViewport(0, 0, (GLsizei)(width), (GLsizei)(height));

	// perspective calculation (same matrix as gluPerspective)
	float f = 1.0f / (float)tan(Deg2Rad(Fov) / 2.0f);
	float aspect = (GLfloat)(width) / (GLfloat)(height);
	float m[16] = {
		f / aspect, 0.0f, 0.0f, 0.0f,
		0.0f, f, 0.0f, 0.0f,
		0.0f, 0.0f, (zFar + zNear) / (zNear - zFar), -1.0f,
		0.0f, 0.0f, (2.0f * zFar * zNear) / (zNear - zFar), 0.0f };

	for (int i = 0; i < 16; i++) m_fProjection[i] = m[i];
}

// Create the OpenGL window
bool CApp::CreateWindowGL(int width, int height)
{
	SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, zBufDepth);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, StencilBufDepth);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

	// the renderer uses shaders: OpenGL ES 3.0 (WebGL 2) in the browser,
	// OpenGL 3.3+ core profile on the desktop (macOS gives 4.1)
#ifdef __EMSCRIPTEN__
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#else
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif

	Uint32 uFlags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
	if (bFullScreen) uFlags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

	m_pWindow = SDL_CreateWindow(appTitle, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, uFlags);
	if (m_pWindow == NULL)
	{
		WriteToLog("Error creating the window!!\n");
		WriteToLog(SDL_GetError());
		return false;
	}

	m_glContext = SDL_GL_CreateContext(m_pWindow);
	if (m_glContext == NULL)
	{
		WriteToLog("Error creating the OpenGL context!!\n");
		WriteToLog(SDL_GetError());
		return false;
	}

	WriteToLog("OpenGL: ");
	WriteToLog((const char *)glGetString(GL_VERSION));
	WriteToLog(" / ");
	WriteToLog((const char *)glGetString(GL_RENDERER));
	WriteToLog("\n");

#ifndef __EMSCRIPTEN__
	SDL_GL_SetSwapInterval(1);	// vsync (the browser always syncs to the display)
#endif

	int w, h;
	SDL_GL_GetDrawableSize(m_pWindow, &w, &h);
	ReshapeGL(w, h);

	return true;
}

void CApp::CalculateFrameRate()
{
	static float framesPerSecond	= 0.0f;
	static float lastTime	        = 0.0f;
	static char strFrameRate[50]	= {0};

	float currentTime = SDL_GetTicks() * 0.001f;

	framesPerSecond++;

	// after 1 second has passed => calculate the FPS
	if (currentTime - lastTime > 1.0f)
	{
		lastTime = currentTime;
		snprintf(strFrameRate, sizeof(strFrameRate), "   FPS: %d", int(framesPerSecond));
		std::string strTitle(appTitle);
		strTitle += strFrameRate;
		strTitle += m_DrawGL.IsPerPixelLighting() ? "   Lighting: Enhanced" : "   Lighting: Original";
		SDL_SetWindowTitle(m_pWindow, strTitle.c_str());
		framesPerSecond = 0.0f;
	}
}

// one fixed simulation step: keyboard movement, animations, collision and gravity
void CApp::OnSimulate(float fTimeStep)
{
	m_fFrameInterval = fTimeStep;

	// move according to the keyboard (mouse look is applied every frame in OnFrame)
	m_Camera.Update(0, 0, m_pKeys, fTimeStep);

	// update animated objects
	m_DrawGL.AnimateObjects(m_pScene);

	// check for camera (player) collision against the world
	m_Camera.CheckCameraCollision(m_pScene, fTimeStep);

	// shotgun: left mouse button or F, FIRE on touch screens (not Ctrl: Ctrl+W closes a browser tab)
	bool bKeyFire = m_pKeys && m_pKeys[SDL_SCANCODE_F];
	if (m_bFireLatched || m_bTriggerHeld || bKeyFire)
	{
		CVector vPos = m_Camera.GetPositionVector();
		CVector vForward = Normalize(m_Camera.GetViewVector() - vPos);
		CVector vRight = Normalize(Cross(vForward, CVector(0.0f, 1.0f, 0.0f)));
		CVector vUp = Cross(vRight, vForward);
		float pos[3] = { vPos.x, vPos.y, vPos.z }, fwd[3] = { vForward.x, vForward.y, vForward.z };
		float right[3] = { vRight.x, vRight.y, vRight.z }, up[3] = { vUp.x, vUp.y, vUp.z };
		if (m_Shotgun.Fire(pos, fwd, right, up)) m_bFireLatched = false;
	}
	m_Shotgun.Update(fTimeStep);
}

void CApp::OnRender()
{
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	// world camera (player) position and direction; the lights are read from the scene
	float view[16];
	m_Camera.GetViewMatrix(view);
	m_DrawGL.SetView(m_fProjection, view, m_Camera.GetPositionVector());

	// the shotgun's glowing balls (and muzzle flash) are point lights too
	std::vector<SLightParams> extraLights;
	m_Shotgun.GetLights(extraLights);
	m_DrawGL.SetExtraLights(extraLights);

	//////////////////////////////////////////////////////////////////////////////////////////////
	// Draw all non transparent polygons first
	m_DrawGL.DrawNonTransparentSurfaces(m_pScene);

	// the balls are opaque: draw them before the transparent pass
	const std::vector<CShotgun::SBall> &balls = m_Shotgun.GetBalls();
	std::vector<CDrawGL::SBallGL> ballsGL(balls.size());
	for (size_t i = 0; i < balls.size(); i++)
	{
		for (int k = 0; k < 3; k++)
		{
			ballsGL[i].pos[k] = balls[i].pos[k];
			ballsGL[i].color[k] = balls[i].color[k] * balls[i].brightness;
		}
		ballsGL[i].radius = CShotgun::BALL_RADIUS;
	}
	m_DrawGL.DrawBalls(m_pScene, ballsGL);

	/////////////////////////////////////////////////////////////////////////////////////////////
	// Draw all transparent polygons sorted from back to front
	m_DrawGL.DrawTransparentSurfaces(m_pScene);

	// the gun, over everything else
#ifndef __EMSCRIPTEN__
	if (!g_bHideGun)
#endif
	{
		CVector vPos = m_Camera.GetPositionVector();
		CVector vForward = Normalize(m_Camera.GetViewVector() - vPos);
		CVector vRight = Normalize(Cross(vForward, CVector(0.0f, 1.0f, 0.0f)));
		CVector vUp = Cross(vRight, vForward);
		m_DrawGL.DrawGun(m_pScene, vPos, vForward, vRight, vUp, m_Shotgun.GetRecoil());
	}

#ifndef __EMSCRIPTEN__
	if (g_pScreenshotFile && SDL_GetTicks() - m_uStartTicks > g_uScreenshotMs)
	{
		int w, h;
		SDL_GL_GetDrawableSize(m_pWindow, &w, &h);
		SaveScreenshotPPM(g_pScreenshotFile, w, h);
		m_bRunning = false;
	}
#endif

	SDL_GL_SwapWindow(m_pWindow);
}

void CApp::OnFrame()
{
	SDL_Event Event;
	while (SDL_PollEvent(&Event))
	{
		OnEvent(&Event);
	}

	Uint32 uNow = SDL_GetTicks();
	float fElapsed = (uNow - m_uLastTicks) * 0.001f;
	m_uLastTicks = uNow;
	if (fElapsed > MaxFrameTime) fElapsed = MaxFrameTime;

	// mouse look every frame, so looking around stays smooth at any refresh rate
	m_Camera.Update(m_iMouseRelX, m_iMouseRelY, NULL, 0.0f);
	m_iMouseRelX = 0;
	m_iMouseRelY = 0;

#ifndef __EMSCRIPTEN__
	if (g_bAutoFire) OnTrigger(SDL_GetTicks() - m_uStartTicks < 1200);
#endif

	// game logic in fixed steps
	m_fAccumulator += fElapsed;
	while (m_fAccumulator >= SimTimeStep)
	{
		OnSimulate(SimTimeStep);
		m_fAccumulator -= SimTimeStep;
	}

	CalculateFrameRate();
	OnRender();
}

void CApp::MainLoopCallback()
{
	s_pInstance->OnFrame();
}

int CApp::OnExecute()
{
	s_pInstance = this;

	m_logFile = fopen(logFile, "w");    // create a log file

	if (OnInit() == false)
	{
		return -1;
	}

#ifdef __EMSCRIPTEN__
	// the browser calls us once per animation frame; this call does not return
	emscripten_set_main_loop(MainLoopCallback, 0, 1);
#else
	while (m_bRunning)
	{
		OnFrame();
	}
#endif

	OnCleanup();

	return 0;
}

void CApp::OnCleanup()
{
	m_DrawGL.DeinitializeGL();
	delete m_pScene;
	if (m_logFile) fclose(m_logFile);
	SDL_GL_DeleteContext(m_glContext);
	SDL_DestroyWindow(m_pWindow);
	SDL_Quit();
}

int main(int argc, char* argv[])
{
	CApp theApp;

	return theApp.OnExecute();
}
