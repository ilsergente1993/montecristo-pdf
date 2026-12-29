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
//
//	CIFXUVMapperReflection.h
//
//		Class implementation file for the Reflection texture coordinate
//	generator class.
//
//***************************************************************************

#include "CIFXUVMapperReflection.h"

CIFXUVMapperReflection::CIFXUVMapperReflection()
{
}

CIFXUVMapperReflection::~CIFXUVMapperReflection()
{
}

IFXRESULT IFXAPI_CALLTYPE CIFXUVMapperReflection_Factory( IFXREFIID interfaceId, void** ppInterface ) {
	IFXRESULT	result;

	if ( ppInterface )
	{

		CIFXUVMapperReflection	*pComponent	= new CIFXUVMapperReflection;

		if ( pComponent )
		{

			pComponent->AddRef();

			result = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}
