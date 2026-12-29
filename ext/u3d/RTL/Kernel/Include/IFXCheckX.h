//***************************************************************************
//
//  Copyright (c) 2002 - 2006 Intel Corporation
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

#if !defined( IFXCHECKX_H )
#define IFXCHECKX_H

#include "IFXDataTypes.h"
#include "IFXException.h"
#include "IFXDebug.h"
#include "IFXResult.h"

#if !defined( _DEBUG )

IFXFORCEINLINE void IFXCHECKX( IFXRESULT result )
{
	if ( IFXFAILURE( result ) )
		throw IFXException( result );
}

#else

inline void IFXCheckX_Inline( IFXRESULT result, const IFXCHAR* pString )
{
	if ( IFXFAILURE( result ) )
	{
		IFXTRACE_GENERIC( pString );
		IFXASSERT( FALSE );
		throw IFXException( result, pString );
	}
}

#endif

#define IFXCHECKX_RESULT( statement, result )	\
			if ( !( statement ) )				\
			{									\
				IFXASSERT( FALSE );				\
				throw IFXException( result );	\
			}

#if defined( _DEBUG )

#ifdef WIN32
#define IFXCHECKX( statement )	\
			IFXCheckX_Inline(	\
				( statement ),	\
				__WFILE__ L"(" __THISLINE__ L") : IFXCHECKX("  L#statement L") failed\n" )
#else
#define IFXCHECKX( statement )	\
			IFXCheckX_Inline(	\
				( statement ),	\
				__WFILE__ L"(" __THISLINE__ L") : IFXCHECKX("  L ## #statement L") failed\n" )
#endif
#endif

#endif
