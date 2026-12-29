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

#include "IFXMemory.h"

U32 g_countActiveSchedulingObjects = 0;

void operator delete( void* pMemory )
{
	if ( NULL != pMemory )
	{
		if( 0 == g_countActiveSchedulingObjects )
		{
			IFXTRACE_GENERIC(L"[IFXCorePluginStatic]: g_countActiveSchedulingObjects == 0\n");
		}

		--g_countActiveSchedulingObjects;

		IFXDeallocate( pMemory );
	}
}

void operator delete[]( void* pMemory )
{
	operator delete( pMemory );
}

void* operator new( size_t byteCount )
{
	void* p = NULL;

	p = IFXAllocate( byteCount );

	if( NULL != p )
		++g_countActiveSchedulingObjects;

	return p;
}

void* operator new[]( size_t byteCount )
{
	return operator new( byteCount );
}
