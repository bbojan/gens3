/* **********************************************************
 * This file is part of the Gens3 3D Engine (browser port).
 * Original engine Copyright 2010 Dimitar Vangelovski.
 *
 * The Gens3 3D Engine is free software; you can redistribute it and/or
 * modify it under the terms of version 2 of the GNU General Public
 * License as published by the Free Software Foundation.
 * **********************************************************/

// Web build only: Emscripten's fixed-function GL emulation (LEGACY_GL_EMULATION)
// does not provide these scalar entry points, so map them onto what it does support.
// Lighting in the emulation is approximate anyway (directional lights only, no
// attenuation, no emission); the WebGL 2 renderer will restore the original look.

#ifdef __EMSCRIPTEN__

#include "common.h"

extern "C" {

void glMaterialf(GLenum face, GLenum pname, GLfloat param)
{
	if (pname == GL_SHININESS)
		glMaterialfv(face, pname, &param);
}

void glLightf(GLenum light, GLenum pname, GLfloat param)
{
	// attenuation (GL_CONSTANT/LINEAR/QUADRATIC_ATTENUATION) is not supported by the emulation
	(void)light; (void)pname; (void)param;
}

void glLightModeli(GLenum pname, GLint param)
{
	// GL_LIGHT_MODEL_LOCAL_VIEWER is not supported by the emulation
	if (pname == GL_LIGHT_MODEL_TWO_SIDE)
		glLightModelf(pname, (GLfloat)param);
}

}

#endif
