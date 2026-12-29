//***************************************************************************
//
//  Copyright (c) 1999 - 2006 Intel Corporation
//
//  Licensed under the Apache License, Version 2.0 (the "License");
//  you may not use this file except in compliance with the License.
//  You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
//  Unless required by applicable law or agreed to in writing, software
//  distributed under the License is distributed on an "AS IS" BASIS,
//  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
//  See the License for the specific language governing permissions and
//  limitations under the License.
//
//***************************************************************************

#ifndef IFXNeighborFace_h
#define IFXNeighborFace_h

#include "IFXDebug.h"
#include "IFXDataTypes.h"

#define IFX_NEIGHBOR_HUGE

#ifdef IFX_NEIGHBOR_HUGE
#define MAX_NBR_MESH_INDEX 0xFFFFFFFF
typedef U32 IFXNBRINDEX;
#else
#define MAX_NBR_MESH_INDEX 0x0000FFFF
typedef U16 IFXNBRINDEX;
#endif

#define IFX_E_MESH_TOO_LARGE MAKE_IFXRESULT_FAIL( IFXRESULT_NEIGHBORMESH, 0x001)

struct IFXCornerFlags
{
	U8 cornerIndex		: 2;
	U8 flippedFlag		: 1;
	U8 collapsedFlag	: 1;

	U8 cornerFlag0		: 1;
	U8 cornerFlag1		: 1;
	U8 cornerFlag2		: 1;
	U8 cornerFlag3		: 1;
};

struct IFXFaceFlags
{
	U8 collapseIndex	: 2;
	U8 duplicateFlag	: 1;

	U8 faceFlag0		: 1;
	U8 faceFlag1		: 1;
	U8 faceFlag2		: 1;
	U8 faceFlag3		: 1;
	U8 faceFlag4		: 1;
};

class IFXNeighborFace
{
public:

    void GetNeighbor(  U32 corner,
					    U32* pNeighborMesh,
					    U32* pNeighborFace,
					    IFXCornerFlags** ppFlags
					  );

    void SetNeighbor(  U32 corner,

                        U32 neighborMesh,
                        U32 neighborFace,
                        IFXCornerFlags flags
					  );

    void SetNeighbor(  U32 corner,
                        U32 neighborMesh,
                        U32 neighborFace,
                        U32 neighborCorner
					  );

    IFXFaceFlags* GetFaceFlags();

    void SetFaceFlags(  IFXFaceFlags flags);

    IFXCornerFlags* GetCornerFlags(  U32 corner);

    void SetCornerFlags(  U32 corner,
						  IFXCornerFlags flags
						);

public:

#ifdef IFX_NEIGHBOR_HUGE

	U32 m_neighborMesh[3];
	U32 m_neighborFace[3];
	IFXCornerFlags m_cornerFlags[3];
	IFXFaceFlags m_faceFlags;

#else

	U16 m_neighborMesh[3];
	U16 m_neighborFace[3];
	IFXCornerFlags m_cornerFlags[3];
	IFXFaceFlags m_faceFlags;

#endif
};

IFXINLINE void IFXNeighborFace::GetNeighbor(  U32 corner,
										    U32* pNeighborMesh,
										    U32* pNeighborFace,
										    IFXCornerFlags** pFlags)
{
	IFXASSERT(corner < 3);
	*pNeighborMesh = U32(m_neighborMesh[corner]);
	*pNeighborFace = U32(m_neighborFace[corner]);
	*pFlags = &(m_cornerFlags[corner]);
}

IFXINLINE void IFXNeighborFace::SetNeighbor(  U32 corner,
										    U32 neighborMesh,
										    U32 neighborFace,
										    IFXCornerFlags flags)
{
	IFXASSERT(corner < 3);
	m_neighborMesh[corner] = neighborMesh;
	m_neighborFace[corner] = neighborFace;
	m_cornerFlags[corner] = flags;
}

IFXINLINE void IFXNeighborFace::SetNeighbor(  U32 corner,
										    U32 neighborMesh,
										    U32 neighborFace,
										    U32 neighborCorner)
{
	IFXASSERT(corner < 3);
	m_neighborMesh[corner] = neighborMesh;
	m_neighborFace[corner] = neighborFace;
	m_cornerFlags[corner].cornerIndex = neighborCorner;
}

IFXINLINE IFXFaceFlags* IFXNeighborFace::GetFaceFlags()
{
	return &m_faceFlags;
}

IFXINLINE void IFXNeighborFace::SetFaceFlags(  IFXFaceFlags flags)
{
	m_faceFlags = flags;
}

IFXINLINE IFXCornerFlags* IFXNeighborFace::GetCornerFlags(  U32 corner)
{
	return &(m_cornerFlags[corner]);
}

IFXINLINE void IFXNeighborFace::SetCornerFlags(  U32 corner,
											  IFXCornerFlags flags)
{
	m_cornerFlags[corner] = flags;
}

#define CORNER_FLAG_DISCONTINUOUS_FINISHED		cornerFlag0
#define CORNER_FLAG_DISCONTINUOUS_NORMAL		cornerFlag1
#define CORNER_FLAG_DISCONTINUOUS_TEXCOORD		cornerFlag2
#define CORNER_FLAG_DISCONTINUOUS_SURFACE		cornerFlag3

#endif
