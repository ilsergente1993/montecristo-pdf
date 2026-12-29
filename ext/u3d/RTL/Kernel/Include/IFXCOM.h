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

#ifndef IFXCOM_H
#define IFXCOM_H

#include "IFXAPI.h"
#include "IFXDataTypes.h"
#include "IFXGUID.h"
#include "IFXResult.h"
#include "IFXArray.h"

struct IFXComponentDescriptor;

extern "C"
IFXRESULT IFXAPI IFXCOMInitialize();

extern "C"
IFXRESULT IFXAPI IFXCOMUninitialize();

extern "C"
IFXRESULT IFXAPI IFXCreateComponent(
									IFXREFCID rComponentId,
									IFXREFIID rInterfaceId,
									void**    ppInterface );

extern "C"
IFXRESULT IFXAPI IFXRegisterComponent(
									  IFXComponentDescriptor* pComponentDescriptor );

extern "C"
IFXRESULT IFXAPI IFXGetPluginsDids( IFXArray<IFXDID*> *&pDidsList );

#define IFX_E_COMPONENT MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_GENERIC, 0x2000 )

#endif
