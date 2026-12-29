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

#ifndef IFXGUID_H
#define IFXGUID_H

#include "IFXDataTypes.h"
#include "IFXAPI.h"

struct IFXGUID
{
	U32	A;
	U16	B,
		C;
	U8	D[ 8 ];
};

typedef IFXGUID IFXCID;

typedef IFXGUID IFXIID;

typedef IFXGUID IFXDID;

typedef IFXGUID IFXPID;

typedef const IFXCID&	IFXREFCID;

typedef const IFXIID&	IFXREFIID;

typedef const IFXGUID&	IFXREFGUID;

typedef const IFXGUID&  IFXREFDID;

typedef const IFXGUID&  IFXREFPID;

#undef IFXDEFINE_GUID

#ifndef IFX_INIT_GUID
#define IFXDEFINE_GUID( name, a0, b0, c0, d0, d1, d2, d3, d4, d5, d6, d7 )	\
		extern "C" const IFXGUID name
#else
#define IFXDEFINE_GUID( name, a0, b0, c0, d0, d1, d2, d3, d4, d5, d6, d7 )	\
		extern "C" const IFXGUID name = { a0, b0, c0, { d0, d1, d2, d3, d4, d5, d6, d7 } }
#endif

#ifdef _MSC_VER
#pragma warning( disable : 4514 )
#endif

inline BOOL IFXAPI operator==( const IFXGUID& guidA, const IFXGUID& guidB )
{
   return (
      ((U32) guidA.A) == ((U32) guidB.A) &&
      ((U16) guidA.B) == ((U16) guidB.B) &&
      ((U32) guidA.C) == ((U32) guidB.C) &&
      ((U32) guidA.D[0]) == ((U32) guidB.D[0]) &&
      ((U32) guidA.D[1]) == ((U32) guidB.D[1]) &&
      ((U32) guidA.D[2]) == ((U32) guidB.D[2]) &&
      ((U32) guidA.D[3]) == ((U32) guidB.D[3]) &&
      ((U32) guidA.D[4]) == ((U32) guidB.D[4]) &&
      ((U32) guidA.D[5]) == ((U32) guidB.D[5]) &&
      ((U32) guidA.D[6]) == ((U32) guidB.D[6]) &&
      ((U32) guidA.D[7]) == ((U32) guidB.D[7]));
}

#endif
