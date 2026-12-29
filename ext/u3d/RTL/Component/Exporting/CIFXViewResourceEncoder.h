//***************************************************************************
//
//  Copyright (c) 2001 - 2006 Intel Corporation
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
//	CIFXViewResourceEncoder.h
//
//		Declaration of the CIFXViewResourceEncoder.
//		The CIFXViewResourceEncoder contains view node encoding functionality
//		that is used by the write manager.
//
//*****************************************************************************

#ifndef CIFXViewResourceEncoder_H
#define CIFXViewResourceEncoder_H

#include "CIFXNodeBaseEncoder.h"
#include "IFXCoreServices.h"
#include "IFXDataBlockX.h"
#include "IFXEncoderX.h"
#include "IFXString.h"
#include "IFXViewResource.h"

class  CIFXViewResourceEncoder : virtual public IFXEncoderX,
							 public CIFXNodeBaseEncoder
{
public:

	friend IFXRESULT IFXAPI_CALLTYPE CIFXViewResourceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );

	U32 IFXAPI 			AddRef ( void );
	U32 IFXAPI 			Release ( void );
	IFXRESULT IFXAPI 	QueryInterface ( IFXREFIID interfaceId, void** ppInterface );

	void	IFXAPI		EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units = 1.0f );
	void	IFXAPI		InitializeX( IFXCoreServices& rCoreServices );
	void	IFXAPI		SetObjectX( IFXUnknown& rObject );

private:

	CIFXViewResourceEncoder();
	~CIFXViewResourceEncoder();

	BOOL	m_bInitialized;
	U32		m_uRefCount;
	IFXViewResource *m_pViewRes;
};

#endif
