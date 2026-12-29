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

#include "IFXCoreCIDs.h"
#include "IFXModel.h"
#include "IFXView.h"
#include "CIFXNodeDecoder.h"
#include "IFXMatrix4x4.h"
#include "IFXCheckX.h"
#include "IFXBlockTypes.h"

CIFXNodeBaseDecoder::CIFXNodeBaseDecoder() :
IFXDEFINEMEMBER(m_pBitStreamX),
IFXDEFINEMEMBER(m_pCoreServices),
IFXDEFINEMEMBER(m_pDataBlockQueueX),
IFXDEFINEMEMBER(m_pNode),
IFXDEFINEMEMBER(m_pSceneGraph)
{
	m_uRefCount = 0;
	m_uLoadId = 0;

	m_unitScale = 1.0f;
}

CIFXNodeBaseDecoder::~CIFXNodeBaseDecoder()
{
}

BOOL CIFXNodeBaseDecoder::CommonNodeReadU3DX( IFXDataBlockX &rDataBlockX )
{
	IFXDECLARELOCAL(IFXSceneGraph, pSG);
	if (IFXFAILURE(m_pNode->GetSceneGraph(&pSG)))
		return FALSE;

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
	rDataBlockX.QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
	m_pNode->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
	pObjectMD->AppendX(pBlockMD);

	CheckInitializedX();

	IFXRELEASE( m_pSceneGraph );
	IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&m_pSceneGraph ));

	IFXDECLARELOCAL(IFXPalette,pNodePalette);
	IFXCHECKX(m_pSceneGraph->GetPalette( IFXSceneGraph::NODE, &pNodePalette ));

	IFXRELEASE( m_pBitStreamX );
	IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&m_pBitStreamX ));
	m_pBitStreamX->SetDataBlockX( rDataBlockX );

	IFXString stringNodeName;
	m_pBitStreamX->ReadIFXStringX( stringNodeName );

	IFXDECLARELOCAL(IFXNameMap, pNameMap);
	m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
	IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::NODE, stringNodeName));

	U32 nParentCount = 0;
	m_pBitStreamX->ReadU32X(nParentCount);

	U32 i;
	for ( i = 0; i < nParentCount; i++) {

		IFXString stringParentNodeName;
		m_pBitStreamX->ReadIFXStringX( stringParentNodeName );

		IFXString sWorldName;
		IFXCHECKX(pNameMap->GetWorldAlias(m_uLoadId, sWorldName));
		if (stringParentNodeName.IsEmpty())
			stringParentNodeName = sWorldName;
		else if (stringParentNodeName != sWorldName)
			IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::NODE, stringParentNodeName));

		U32 uParentId = 0;

#ifdef _DEBUG
		IFXRESULT iFindResult =
#endif
			pNodePalette->Find( &stringParentNodeName, &uParentId );
		IFXASSERT(IFXSUCCESS(iFindResult));

		IFXDECLARELOCAL(IFXNode,pParentNode);
		IFXCHECKX(pNodePalette->GetResourcePtr( uParentId, IID_IFXNode, (void**)&pParentNode ));
		IFXCHECKX(m_pNode->AddParent( pParentNode ));

		IFXMatrix4x4 matrix;

		U32 j;
		for ( j = 0; j < 16; j++)
			m_pBitStreamX->ReadF32X(matrix[j]);

		IFXCHECKX(m_pNode->SetMatrix(i, &matrix));
	}
	return TRUE;
}

void CIFXNodeBaseDecoder::InitializeX(const IFXLoadConfig &lc)
{

	IFXRELEASE(m_pDataBlockQueueX);
	IFXCHECKX(IFXCreateComponent( CID_IFXDataBlockQueueX, IID_IFXDataBlockQueueX, (void**)&m_pDataBlockQueueX ));

	lc.m_pCoreServices->AddRef();
	IFXRELEASE(m_pCoreServices);
	m_pCoreServices = lc.m_pCoreServices;
	m_uLoadId = lc.m_loadId;
	m_bExternal = lc.m_external;
	if( lc.m_units > 0.0f )
		m_unitScale = lc.m_units;
}

void CIFXNodeBaseDecoder::CheckInitializedX( )
{
	if ( NULL == m_pCoreServices || NULL == m_pNode ) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}
}

void CIFXNodeBaseDecoder::CreateObjectX(IFXDataBlockX &rDataBlockX, IFXREFCID cid)
{
	if (NULL == m_pNode) {
		U32 uBlockType;
		rDataBlockX.GetBlockTypeX(uBlockType);

		IFXDECLARELOCAL(IFXUnknown,pObject);
		IFXCHECKX(IFXCreateComponent( cid, IID_IFXUnknown, (void**)&pObject ));
		IFXDECLARELOCAL(IFXMarker,pMarker );
		IFXCHECKX(pObject->QueryInterface( IID_IFXMarker, (void**)&pMarker ));
		IFXDECLARELOCAL(IFXSceneGraph,pSceneGraph);
		IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));
		IFXCHECKX(pMarker->SetSceneGraph( pSceneGraph ));
		pMarker->SetExternalFlag(m_bExternal);
		pMarker->SetPriority(rDataBlockX.GetPriorityX(), FALSE, FALSE);
		IFXCHECKX(pObject->QueryInterface( IID_IFXNode, (void**)&m_pNode));

		IFXDECLARELOCAL( IFXBitStreamX, pBitStreamX );
		IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX ));
		pBitStreamX->SetDataBlockX( rDataBlockX );

		IFXString sBlockName;
		pBitStreamX->ReadIFXStringX( sBlockName );
		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
		IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::NODE, sBlockName));

		IFXDECLARELOCAL(IFXPalette,pSGPalette);
		IFXCHECKX(pSceneGraph->GetPalette( IFXSceneGraph::NODE, &pSGPalette ));

		U32 uResourceID;
		IFXRESULT iResultPaletteFind = pSGPalette->Find( &sBlockName, &uResourceID );
		if ( IFX_E_CANNOT_FIND == iResultPaletteFind  ) {
			IFXCHECKX(pSGPalette->Add( &sBlockName, &uResourceID ));
		}

		ReplaceNodeX(uResourceID,*m_pNode);
		AddParentNodePlaceholderX(rDataBlockX);
	}
}

void CIFXNodeBaseDecoder::AddParentNodePlaceholderX( IFXDataBlockX &rDataBlockX )
{
	IFXDECLARELOCAL(IFXSceneGraph,pScenegraph);
	IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pScenegraph ));

	IFXDECLARELOCAL(IFXPalette,pNodePalette);
	IFXCHECKX(pScenegraph->GetPalette( IFXSceneGraph::NODE, &pNodePalette ));

	IFXDECLARELOCAL(IFXBitStreamX,pBitStreamX);
	{
		IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX ));
		pBitStreamX->SetDataBlockX( rDataBlockX );
	}

	IFXString sParentNodeName;
	U32 uParentCount;

	pBitStreamX->ReadIFXStringX( sParentNodeName );
	pBitStreamX->ReadU32X(uParentCount);

	U32 i;
	for ( i = 0; i < uParentCount; i++) {

		pBitStreamX->ReadIFXStringX( sParentNodeName );
		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		IFXCHECKX(m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap));
		IFXString sWorldName;
		IFXCHECKX(pNameMap->GetWorldAlias(m_uLoadId, sWorldName));
		if (sParentNodeName.IsEmpty())
			sParentNodeName = sWorldName;
		else if (sParentNodeName != sWorldName)
			IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::NODE, sParentNodeName));

		U32 uResourceId = 0;
		IFXRESULT iFindResult = pNodePalette->Find( &sParentNodeName, &uResourceId );

		if ( IFX_E_CANNOT_FIND == iFindResult )
			IFXCHECKX(pNodePalette->Add( &sParentNodeName, &uResourceId ));

		IFXDECLARELOCAL(IFXNode,pParentNode);
		IFXRESULT iResultGet = pNodePalette->GetResourcePtr( uResourceId, IID_IFXNode, (void**)&pParentNode );

		if (IFX_E_PALETTE_NULL_RESOURCE_POINTER == iResultGet) {
			IFXCHECKX(IFXCreateComponent( CID_IFXGroup, IID_IFXNode, (void**)&pParentNode ));

			IFXCHECKX(pParentNode->SetSceneGraph( pScenegraph ));
			pParentNode->SetExternalFlag(m_bExternal);

			IFXDECLARELOCAL(IFXUnknown,pUnknown);
			IFXCHECKX(pParentNode->QueryInterface( IID_IFXUnknown, (void**)&pUnknown ));
			IFXCHECKX(pNodePalette->SetResourcePtr( uResourceId, pUnknown ));
		}

		F32 tmp;
		U32 j;
		for ( j = 0; j < 16; j++)
			pBitStreamX->ReadF32X(tmp);
	}
}

void CIFXNodeBaseDecoder::ReplaceNodeX( U32 uResourceId, IFXUnknown &rUnknownNode )
{

	IFXDECLARELOCAL(IFXNode,pNewNode);
	IFXCHECKX(rUnknownNode.QueryInterface(IID_IFXNode,(void**)&pNewNode));

	IFXDECLARELOCAL(IFXSceneGraph,pScenegraph);
	IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pScenegraph ));
	IFXDECLARELOCAL(IFXPalette,pNodePalette);
	IFXCHECKX(pScenegraph->GetPalette( IFXSceneGraph::NODE, &pNodePalette ));

	IFXDECLARELOCAL(IFXNode,pOldNode);
	IFXRESULT iResultGetResource = pNodePalette->GetResourcePtr( uResourceId, IID_IFXNode, (void**)&pOldNode );

	if(IFXSUCCESS(iResultGetResource)) {

		IFXNode* pChildNR = NULL;
		U32 count, i;
		pChildNR = pOldNode->GetChildNR( 0 );
		while ( NULL != pChildNR)
		{
			count = pChildNR->GetNumberOfParents();
			for (i = 0; i < count; i++)
			{
				if (pOldNode == pChildNR->GetParentNR(i))
					IFXCHECKX(pChildNR->RemoveParent(i));
			}
			IFXCHECKX(pChildNR->AddParent( pNewNode ));
			pChildNR = pOldNode->GetChildNR( 0 );
		}

		IFXCHECKX(pOldNode->Prune());

		IFXCHECKX(pOldNode->SetSceneGraph( NULL ));
	}

	IFXCHECKX(pNodePalette->SetResourcePtr( uResourceId, &rUnknownNode ));
}
