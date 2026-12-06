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
#include "MeshTface.h"

CMeshTface::CMeshTface()
{
	m_TVertIndex[0] = 0;
	m_TVertIndex[1] = 0;
	m_TVertIndex[2] = 0;
}

CMeshTface::CMeshTface(const CMeshTface &other)
{
	m_TVertIndex[0] = other.GetTVertIndex(0);
	m_TVertIndex[1] = other.GetTVertIndex(1);
	m_TVertIndex[2] = other.GetTVertIndex(2);
}

CMeshTface::CMeshTface(int tvn0, int tvn1, int tvn2)
{
	m_TVertIndex[0] = tvn0;
	m_TVertIndex[1] = tvn1;
	m_TVertIndex[2] = tvn2;
}

CMeshTface::~CMeshTface()
{
}
