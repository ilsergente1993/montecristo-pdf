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
//  CIFXWriteManager.h
//
//  DESCRIPTION
//    This module defines the CIFXWriteManager component.  It is used to...
//
//  NOTES
//
//***************************************************************************
///@todo: usage
#ifndef __CIFXWRITEMANAGER_H__
#define __CIFXWRITEMANAGER_H__

#include "IFXWriteManager.h"
#include "IFXBlockWriterX.h"
#include "IFXCoreServices.h"
#include "IFXSceneGraph.h"
#include "IFXDataBlockQueueX.h"
#include "IFXAutoRelease.h"
#include "IFXArray.h"
#include "IFXExtensionEncoderX.h"

class CIFXWriteManager : public IFXWriteManager
{
	CIFXWriteManager();
	virtual ~CIFXWriteManager();
	friend IFXRESULT IFXAPI_CALLTYPE CIFXWriteManager_Factory( IFXREFIID interfaceId, void** ppInterface );

public:

	U32 IFXAPI      AddRef ();
	U32 IFXAPI      Release ();
	IFXRESULT IFXAPI  QueryInterface ( IFXREFIID interfaceId, void** ppInterface );

	virtual IFXRESULT IFXAPI  Initialize( IFXCoreServices *pCoreServices );
	virtual IFXRESULT IFXAPI  Write( IFXWriteBuffer *pWriteBuffer, IFXExportOptions eExportOptions );
	virtual IFXRESULT IFXAPI  SetQualityFactor( U32 uQualityFactor, IFXExportOptions ePalettes );

private:

	struct IFXExtBlocktype
	{
		IFXCID m_cid;
		U32 m_blocksCount;
		U32	*m_blockTypes;
		IFXExtBlocktype()  { m_blocksCount = 0; m_blockTypes = NULL; };
		~IFXExtBlocktype() { if( m_blockTypes ) delete m_blockTypes; };
	};

	void ComponentIsMarkedForWrite( IFXUnknown* pInUnknown, BOOL* pbOutMarked );

	void PutPalette( IFXSceneGraph::EIFXPalette ePalette );

	void WriteQueueX();

	void SetQualityOnPalette( U32 qualityFactor, IFXSceneGraph::EIFXPalette ePalette );

	void HandleExtensionsX( IFXEncoderX *pEncoder, IFXDataBlockQueueX *pDBQueue );

	void CreateNewObjectDeclarationBlockX( U32 *blockTypes, IFXExtensionData *pExtData,
		IFXDataBlockQueueX& rDataBlockQueue );

	U32 m_uRefCount;

	IFXDECLAREMEMBER(IFXSceneGraph,m_pScenegraph);
	IFXDECLAREMEMBER(IFXCoreServices,m_pCoreServices);
	IFXDECLAREMEMBER(IFXDataBlockQueueX,m_pPriorityQueue);
	IFXDECLAREMEMBER(IFXBlockWriterX,m_pBlockWriter);
	IFXExportOptions m_ExportOptions;

	U32 m_newObjectBlockType;

	IFXArray<IFXExtBlocktype> m_extCIDs;
};

#endif
