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

#ifndef IFXModifierBaseDecoder_H
#define IFXModifierBaseDecoder_H

#include "IFXCoreServices.h"
#include "IFXDataBlockQueueX.h"
#include "IFXAutoRelease.h"
#include "IFXSceneGraph.h"
#include "IFXDecoderX.h"

class IFXModifierBaseDecoder
{
protected:

	IFXModifierBaseDecoder();
	virtual ~IFXModifierBaseDecoder() = 0;

	void InitializeX(const IFXLoadConfig &rLoadConfig);
	void CreateObjectX(IFXDataBlockX &rDataBlockX, IFXREFCID cid);
	void ProcessChainX( IFXDataBlockX &rDataBlockX );

	U32 m_uRefCount;
	U32 m_uLoadId;
	U32 m_uChainPosition;
	IFXSceneGraph::EIFXPalette m_ePalette;
	BOOL m_bExternal;
	IFXString m_stringObjectName;
	IFXDECLAREMEMBER(IFXCoreServices,m_pCoreServices);
	IFXDECLAREMEMBER(IFXDataBlockQueueX,m_pDataBlockQueueX);
	IFXDECLAREMEMBER(IFXUnknown,m_pObject);
};

#endif
