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

#ifndef CIFXConnector_h
#define CIFXConnector_h

#include "IFXConnection.h"
#include "IFXConnectionServer.h"

class CIFXConnector : public IFXConnection, public IFXConnectionServer
{

		U32 IFXAPI 			AddRef ();
		U32 IFXAPI 			Release ();
		IFXRESULT IFXAPI 	QueryInterface ( IFXREFIID interfaceId, void** ppInterface );

		IFXRESULT	IFXAPI   GetReference(
											IFXREFIID	rInterfaceId,
											void**		ppInterface );

		IFXRESULT	IFXAPI   SetReference( IFXUnknown* pUnknown );

		friend IFXRESULT IFXAPI_CALLTYPE CIFXConnector_Factory( IFXREFIID interfaceId, void** ppInterface );

	private:

				CIFXConnector();
		virtual	~CIFXConnector();

		U32			m_refCount;
		IFXUnknown	*m_pServerUnknown;
};

#endif
