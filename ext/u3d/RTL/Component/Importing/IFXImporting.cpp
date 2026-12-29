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

#include "IFXMemory.h"
#include "IFXPlugin.h"
#include "IFXImportingCIDs.h"
#include "IFXExportingCIDs.h"
#include "IFXSchedulingCIDs.h"
#include "IFXCoreCIDs.h"
#include "IFXRenderingCIDs.h"
#include "IFXOSUtilities.h"

extern IFXRESULT IFXAPI_CALLTYPE CIFXAuthorCLODDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXGroupDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXLightDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXLightResourceDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXMaterialDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXModelDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXAnimationModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXMotionDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXGlyphGeneratorDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXShaderLitTextureDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXTextureDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXSubdivisionModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXShadingModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXDecoderChainX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXViewResourceDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXViewDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXBlockReaderX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXBTTHash_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXLoadManager_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXNameMap_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXStdioReadBufferX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXInternetReadBufferX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXPointSetDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXLineSetDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXBoneWeightsModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXCLODModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXDummyModifierDecoder_Factory( IFXREFIID interfaceId, void** ppInterface );

extern U32 g_countActiveObjects;

static IFXComponentDescriptor gs_componentDescriptorList[] =
{
	{
		&CID_IFXAuthorCLODDecoder,
		{CIFXAuthorCLODDecoder_Factory},
		1
	},
	{
		&CID_IFXGroupDecoder,
		{CIFXGroupDecoder_Factory},
		1
	},
	{
		&CID_IFXLightDecoder,
		{CIFXLightDecoder_Factory},
		1
	},
	{
		&CID_IFXLightResourceDecoder,
		{CIFXLightResourceDecoder_Factory},
			1
	},
	{
		&CID_IFXViewResourceDecoder,
		{CIFXViewResourceDecoder_Factory},
		1
	},
	{
		&CID_IFXMaterialDecoder,
		{CIFXMaterialDecoder_Factory},
		1
	},
	{
		&CID_IFXModelDecoder,
		{CIFXModelDecoder_Factory},
		1
	},
	{
		&CID_IFXAnimationModifierDecoder,
		{CIFXAnimationModifierDecoder_Factory},
		1
	},
	{
		&CID_IFXMotionDecoder,
		{CIFXMotionDecoder_Factory},
		1
	},
	{
		&CID_IFXGlyphGeneratorDecoder,
		{CIFXGlyphGeneratorDecoder_Factory},
			1
	},
	{
		&CID_IFXShaderLitTextureDecoder,
		{CIFXShaderLitTextureDecoder_Factory},
		1
	},
	{
		&CID_IFXTextureDecoder,
		{CIFXTextureDecoder_Factory},
		1
	},
	{
		&CID_IFXSubdivisionModifierDecoder,
		{CIFXSubdivisionModifierDecoder_Factory},
		1
	},
	{
		&CID_IFXShadingModifierDecoder,
		{CIFXShadingModifierDecoder_Factory},
			1
	},
	{
		&CID_IFXDecoderChainX,
		{CIFXDecoderChainX_Factory},
			1
	},
	{
		&CID_IFXViewDecoder,
			{CIFXViewDecoder_Factory},
			1
	},
	{
		&CID_IFXBlockReaderX,
			{CIFXBlockReaderX_Factory},
			1
	},
	{
		&CID_IFXBTTHash,
		{CIFXBTTHash_Factory},
			1
	},
	{
		&CID_IFXLoadManager,
		{CIFXLoadManager_Factory},
			1
	},
	{
		&CID_IFXStdioReadBuffer,
		{CIFXStdioReadBufferX_Factory},
			1
	},
	{
		&CID_IFXStdioReadBufferX,
		{CIFXStdioReadBufferX_Factory},
			1
	},
	{
		&CID_IFXInternetReadBuffer,
			{CIFXInternetReadBufferX_Factory},
			1
	},
	{
		&CID_IFXInternetReadBufferX,
			{CIFXInternetReadBufferX_Factory},
			1
	},
	{
		&CID_IFXPointSetDecoder,
			{CIFXPointSetDecoder_Factory},
			1
	},
	{
		&CID_IFXLineSetDecoder,
			{CIFXLineSetDecoder_Factory},
			1
	},
	{
		&CID_IFXBoneWeightsModifierDecoder,
			{CIFXBoneWeightsModifierDecoder_Factory},
			1
	},
	{
		&CID_IFXCLODModifierDecoder,
			{CIFXCLODModifierDecoder_Factory},
			1
	},
	{
		&CID_IFXDummyModifierDecoder,
		{CIFXDummyModifierDecoder_Factory},
		1
	}
};

IFXRESULT IFXAPI_CALLTYPE IFXImportingStartup()
{
	IFXRESULT result = IFX_OK;

	IFXOSInitialize();

	IFXDEBUG_STARTUP();

	return result;
}

IFXRESULT IFXAPI_CALLTYPE IFXImportingShutdown()
{
	IFXRESULT result = IFX_OK;

	IFXDEBUG_SHUTDOWN();

	IFXOSUninitialize();

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXPluginRegister(
								   U32* pComponentNumber,
								   IFXComponentDescriptor** ppComponentDescriptorList )
{
	IFXRESULT result = IFX_OK;

#ifdef U3D_STATIC_PLUGINS

	static BOOL s_started = FALSE;
	if( !s_started )
	{
		IFXImportingStartup();
		s_started = TRUE;
	}
#endif

	if( 0 != pComponentNumber && 0 != ppComponentDescriptorList )
	{
		*pComponentNumber =
			sizeof(gs_componentDescriptorList)/sizeof(IFXComponentDescriptor);
		*ppComponentDescriptorList = gs_componentDescriptorList;
	}
	else
		result = IFX_E_PARAMETER_NOT_INITIALIZED;

	return result;
}

extern "C"
IFXRESULT IFXAPI IFXPluginCanUnloadNow()
{
	IFXRESULT result = IFX_OK;

	if( 0 != g_countActiveObjects )

		result = IFX_E_NOT_DONE;

	return result;
}
