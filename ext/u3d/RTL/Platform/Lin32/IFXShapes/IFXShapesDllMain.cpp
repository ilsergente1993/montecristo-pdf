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

#ifndef STRICT
#define STRICT  1
#endif

#include "IFXAPI.h"
#include "IFXResult.h"
#include "IFXDebug.h"

extern IFXRESULT IFXAPI_CALLTYPE IFXShapesStartup();
extern IFXRESULT IFXAPI_CALLTYPE IFXShapesShutdown();

void __attribute((constructor)) PluginStartUp( void )
{
    IFXRESULT result = IFXShapesStartup();

	if( IFXFAILURE( result ) )
		IFXTRACE_GENERIC(L"IFXCore failed to start up successfully");
}

void __attribute((destructor)) PluginShutDown( void )
{
    IFXRESULT result = IFXShapesShutdown();

	if( IFXFAILURE( result ) )
		IFXTRACE_GENERIC(L"IFXCore failed to shut down successfully");
}
