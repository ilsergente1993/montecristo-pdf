//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef IFXDecoderX_H
#define IFXDecoderX_H

#include "IFXCoreServices.h"
#include "IFXDataBlockX.h"
#include "IFXNameMap.h"
#include "IFXSceneGraph.h"

struct IFXLoadConfig
{
	IFXLoadConfig()
	{
		m_pCoreServices = NULL;
		m_loadId = 0;
		m_external = 0;
		m_palette = IFXSceneGraph::NUMBER_OF_PALETTES;
		m_units = 1.0f;
	};

	IFXLoadConfig(	IFXCoreServices *pCS,
					U32 loadID,
					BOOL external,
					IFXSceneGraph::EIFXPalette palette,
					F64 units = 1.0f )
	{
		if( pCS )
		{
			pCS->AddRef();
			m_pCoreServices = pCS;
		}
		m_loadId = loadID;
		m_external = external;
		m_palette = palette;
		m_units = units;
	};

	~IFXLoadConfig()
	{
		IFXRELEASE(m_pCoreServices);
	};

	IFXCoreServices* m_pCoreServices;

	U32 m_loadId;

	BOOL m_external;

    IFXSceneGraph::EIFXPalette m_palette;

	F64 m_units;
};

IFXDEFINE_GUID(IID_IFXDecoderX,
0x4ec3879a, 0x2d4f, 0x4860, 0x9d, 0x53, 0x15, 0xa2, 0x68, 0xb2, 0xb6, 0x9c);

class  IFXDecoderX : virtual public IFXUnknown
{
public:

	virtual void IFXAPI  InitializeX( const IFXLoadConfig &pConfig ) = 0;

	virtual void IFXAPI  PutNextBlockX(IFXDataBlockX &rDataBlockX) = 0;

	virtual void IFXAPI  TransferX(IFXRESULT &rWarningPartialTransfer) = 0;
};

#define IFX_W_PARTIAL_TRANSFER		MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_LOADER, 0x0001 )

#endif
