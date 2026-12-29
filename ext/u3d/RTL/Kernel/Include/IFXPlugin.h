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

#ifndef IFXPLUGIN_H
#define IFXPLUGIN_H

#include "IFXAPI.h"
#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXGUID.h"
#include "IFXDebug.h"

typedef IFXRESULT (IFXAPI_CALLTYPE *IFXFactoryFunction)(
											IFXREFIID interfaceId,
			   								void**	  ppInterface );

typedef IFXRESULT (IFXAPI_CALLTYPE *IFXCLIFactoryFunction )(
											IFXREFCID componentId,
											IFXREFIID interfaceId,
											void** ppInterface );

struct IFXComponentDescriptor
{
	const IFXCID* pComponentId;
	union
	{
		IFXFactoryFunction pFactoryFunction;
		IFXCLIFactoryFunction pCLIFactoryFunction;
	};
	I32 Version;
};

struct IFXCategoryDescriptor
{
	const IFXPID* pPlugPointId;
	const IFXCID* pComponentId;
};

typedef IFXRESULT ( IFXAPI_CALLTYPE *IFXPluginRegisterFunction )(
						U32* pNumberOfComponents,
						IFXComponentDescriptor** pComponentDescriptorList);

typedef IFXRESULT ( IFXAPI_CALLTYPE *IFXPluginRegisterDidsFunction )(
						U32* pNumberOfDids,
						IFXDID** ppDidsList);

typedef IFXRESULT ( IFXAPI_CALLTYPE *IFXPluginCanUnloadNowFunction )();

#endif
