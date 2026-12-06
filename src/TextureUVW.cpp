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
#include "TextureUVW.h"

CTextureUVW::CTextureUVW()
: u(0.0f)
, v(0.0f)
, w(0.0f)
{
}

CTextureUVW::CTextureUVW(const CTextureUVW &other)
{
	u = other.GetU();
	v = other.GetV();
	w = other.GetW();
}

CTextureUVW::CTextureUVW(float u2, float v2, float w2)
: u(u2)
, v(v2)
, w(w2)
{
}

CTextureUVW::~CTextureUVW()
{
}
