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
#include "ColorRGB.h"

CColorRGB::CColorRGB()
: r(0.0f)
, g(0.0f)
, b(0.0f)
{
}

CColorRGB::CColorRGB(const CColorRGB &other)
{
	r = other.GetR();
	g = other.GetG();
	b = other.GetB();
}

CColorRGB::CColorRGB(float r2, float g2, float b2)
: r(r2)
, g(g2)
, b(b2)
{
}

CColorRGB::~CColorRGB()
{
}
