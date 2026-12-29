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

#include "IFXExportingCIDs.h"
#include "IFXMemory.h"
#include "IFXOSUtilities.h"
#include "IFXPlugin.h"

extern IFXRESULT IFXAPI_CALLTYPE CIFXAuthorGeomCompiler_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXAuthorCLODEncoderX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXMaterialResourceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXMotionResourceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXGlyphGeneratorEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXShaderLitTextureEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXSubdivisionModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXShadingModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXAnimationModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXGroupNodeEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXLightNodeEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXLightResourceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXModelNodeEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXViewNodeEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXViewResourceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXFileReferenceEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXBlockPriorityQueueX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXBlockWriterX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXWriteManager_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXStdioWriteBufferX_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXPointSetEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXLineSetEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXBoneWeightsModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXCLODModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );
extern IFXRESULT IFXAPI_CALLTYPE CIFXDummyModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface );

extern U32 g_countActiveObjects;

static IFXComponentDescriptor gs_componentDescriptorList[] =
{
	{
		&CID_IFXAuthorCLODEncoderX,
		{CIFXAuthorCLODEncoderX_Factory},
		1
	},
	{
		&CID_IFXAnimationModifierEncoder,
		{CIFXAnimationModifierEncoder_Factory},
		1
	},
	{
		&CID_IFXMaterialResourceEncoder,
		{CIFXMaterialResourceEncoder_Factory},
		1
	},
	{
		&CID_IFXMotionResourceEncoder,
		{CIFXMotionResourceEncoder_Factory},
		1
	},
	{
		&CID_IFXGlyphGeneratorEncoder,
		{CIFXGlyphGeneratorEncoder_Factory},
		1
	},
	{
		&CID_IFXShaderLitTextureEncoder,
		{CIFXShaderLitTextureEncoder_Factory},
		1
	},
	{
		&CID_IFXSubdivisionModifierEncoder,
		{CIFXSubdivisionModifierEncoder_Factory},
		1
	},
	{
		&CID_IFXShadingModifierEncoder,
		{CIFXShadingModifierEncoder_Factory},
		1
	},
	{
		&CID_IFXGroupNodeEncoder,
		{CIFXGroupNodeEncoder_Factory},
		1
	},
	{
		&CID_IFXLightNodeEncoder,
		{CIFXLightNodeEncoder_Factory},
		1
	},
	{
		&CID_IFXLightResourceEncoder,
		{CIFXLightResourceEncoder_Factory},
		1
	},
	{
		&CID_IFXViewResourceEncoder,
		{CIFXViewResourceEncoder_Factory},
		1
	},
	{
		&CID_IFXModelNodeEncoder,
		{CIFXModelNodeEncoder_Factory},
		1
	},
	{
		&CID_IFXViewNodeEncoder,
		{CIFXViewNodeEncoder_Factory},
		1
	},
	{
		&CID_IFXFileReferenceEncoder,
		{CIFXFileReferenceEncoder_Factory},
		1
	},
	{
		&CID_IFXBlockPriorityQueueX,
		{CIFXBlockPriorityQueueX_Factory},
		1
	},
	{
		&CID_IFXBlockWriterX,
		{CIFXBlockWriterX_Factory},
		1
	},
	{
		&CID_IFXWriteManager,
		{CIFXWriteManager_Factory},
		1
	},
	{
		&CID_IFXAuthorGeomCompiler,
		{CIFXAuthorGeomCompiler_Factory},
		1
	},
	{
		&CID_IFXStdioWriteBuffer,
		{CIFXStdioWriteBufferX_Factory},
		1
	},
	{
		&CID_IFXStdioWriteBufferX,
		{CIFXStdioWriteBufferX_Factory},
		1
	},
	{
		&CID_IFXPointSetEncoder,
		{CIFXPointSetEncoder_Factory},
		1
	},
	{
		&CID_IFXLineSetEncoderX,
		{CIFXLineSetEncoder_Factory},
		1
	},
	{
		&CID_IFXBoneWeightsModifierEncoder,
		{CIFXBoneWeightsModifierEncoder_Factory},
		1
	},
	{
		&CID_IFXCLODModifierEncoder,
		{CIFXCLODModifierEncoder_Factory},
		1
	},
	{
		&CID_IFXDummyModifierEncoder,
		{CIFXDummyModifierEncoder_Factory},
		1
	}
};

IFXRESULT IFXAPI_CALLTYPE IFXExportingStartup()
{
	IFXRESULT result = IFX_OK;

	IFXOSInitialize();

	IFXDEBUG_STARTUP();

	return result;
}

IFXRESULT IFXAPI_CALLTYPE IFXExportingShutdown()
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
