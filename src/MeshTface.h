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

class CMeshTface
{	
public:

	CMeshTface();
	CMeshTface(const CMeshTface &other);
	CMeshTface(int tvn0, int tvn1, int tvn2);
	~CMeshTface();

	void	SetTVertIndex(int iIndex, int iValue) { m_TVertIndex[iIndex] = iValue; }

	int     GetTVertIndex(int iIndex) const { return m_TVertIndex[iIndex]; }

private:
	int     m_TVertIndex[3];
};
