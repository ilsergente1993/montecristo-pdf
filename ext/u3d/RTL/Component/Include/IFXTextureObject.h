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

#ifndef __IFXTEXTURE_OBJECT_H__
#define __IFXTEXTURE_OBJECT_H__

#include "IFXCoreCIDs.h"

#include "IFXMarkerX.h"
#include "IFXRenderContext.h"
#include "IFXEnums.h"
#include "IFXBlockTypes.h"
#include "IFXArray.h"

class IFXRenderContext;

class STextureSourceInfo;

IFXDEFINE_GUID(IID_IFXTextureObject,
0xdec1b7aa, 0x3dc7, 0x11d3, 0x81, 0xf4, 0x0, 0x4, 0xac, 0x2e, 0xdb, 0xcd);

IFXDEFINE_GUID(IID_IFXTextureImageTools,
0x4159dafc, 0x3e4a, 0x45a2, 0x92, 0xcb, 0x16, 0x14, 0x3e, 0x7d, 0x74, 0x47);

const U32 IFX_MAX_CONTINUATIONIMAGE_COUNT = 4;

struct STextureOutputInfo
{
	U32 m_width;
	U32 m_height;
	U8* m_pData;
	U32 m_pitch;
	IFXenum eRenderFormat;
	IFXenum eChannelOrder;
};

class IFXTextureObject : virtual public IFXMarkerX
{
public:

	enum Format
	{
		IFXTEXTUREMAP_FORMAT_LUMINANCE			= 1,
		IFXTEXTUREMAP_FORMAT_RGB24				= 2,
		IFXTEXTUREMAP_FORMAT_BGR24				= 3,
		IFXTEXTUREMAP_FORMAT_RGBA32				= 4,
		IFXTEXTUREMAP_FORMAT_BGRA32				= 5,
		IFXTEXTUREMAP_FORMAT_ALPHA				= 6,
		IFXTEXTUREMAP_FORMAT_LUMINANCE_ALPHA	= 7
	};

	enum
	{
		TextureType_Jpeg24  = 1,
		TextureType_Png		= 2,
		TextureType_Jpeg8	= 3
	};

	enum ChannelType
	{
			IFXIMAGECHANNEL_ALPHA		= 0x01,
			IFXIMAGECHANNEL_BLUE		= 0x02,
			IFXIMAGECHANNEL_GREEN		= 0x04,
			IFXIMAGECHANNEL_RED			= 0x08,
			IFXIMAGECHANNEL_LUMINANCE	= 0x10
	};

	virtual IFXRESULT IFXAPI  MakeDirty(IFXRenderContext* pRenderContext) = 0;

	virtual IFXRESULT IFXAPI  SetRawImage(STextureSourceInfo* pImageInfo, void* pImage) = 0;

	virtual IFXRESULT IFXAPI  GetRenderImage(STextureOutputInfo& rImageInfo) = 0;

	virtual IFXRESULT IFXAPI  ForceCompressionState( IFXenum eCompressionState ) = 0;

	virtual IFXRESULT IFXAPI  GetCompressedState( IFXenum* eCompressionState ) = 0;

	virtual IFXRESULT IFXAPI  SetDefaultTexture() = 0;

	virtual IFXRESULT IFXAPI  GetWidth( U32 *puValue)  = 0;

	virtual IFXRESULT IFXAPI  SetWidth( U32  uValue)   = 0;

	virtual IFXRESULT IFXAPI  GetHeight( U32 *puValue) = 0;

	virtual IFXRESULT IFXAPI  SetHeight( U32  uValue)  = 0;

	virtual IFXRESULT IFXAPI  GetFormat( U32 *puValue) = 0;

	virtual IFXRESULT IFXAPI  SetAnimated( BOOL  bValue)   = 0;

	virtual IFXRESULT IFXAPI  GetRenderFormat(IFXenum& eFormat) = 0;

	virtual IFXRESULT IFXAPI  SetRenderFormat(IFXenum eFormat)   = 0;

	virtual IFXRESULT IFXAPI  GetKeepDecompressed( BOOL *pbValue) = 0;

	virtual IFXRESULT IFXAPI  SetKeepDecompressed( BOOL  bValue)   = 0;

	virtual IFXRESULT IFXAPI  GetKeepCompressed( BOOL *pbValue) = 0;

	virtual IFXRESULT IFXAPI  SetKeepCompressed( BOOL bValue) = 0;

	virtual IFXRESULT IFXAPI  GetMagFilterMode( IFXenum *peFilterMode)  = 0;

	virtual IFXRESULT IFXAPI  SetMagFilterMode( IFXenum  eFilterMode)   = 0;

	virtual IFXRESULT IFXAPI  GetMinFilterMode( IFXenum *peFilterMode)  = 0;

	virtual IFXRESULT IFXAPI  SetMinFilterMode( IFXenum  eFilterMode)   = 0;

	virtual IFXRESULT IFXAPI  GetMipMode( IFXenum *peMipMode)  = 0;

	virtual IFXRESULT IFXAPI  SetMipMode( IFXenum eMipMode)   = 0;

	virtual IFXRESULT IFXAPI  GetTextureSource( IFXenum *peTextureSource) = 0;

	virtual IFXRESULT IFXAPI  SetTextureSource( IFXenum eTextureSource)   = 0;

	virtual IFXRESULT IFXAPI  GetTextureType( IFXenum *puMapType) = 0;

	virtual IFXRESULT IFXAPI  SetTextureType( IFXenum  uMapType) = 0;

	virtual IFXRESULT IFXAPI  GetCubeMapTexture(
							IFXenum ePosition,
							IFXTextureObject **ppTexture) = 0;

	virtual IFXRESULT IFXAPI  SetCubeMapTexture( U32 uTextureName, IFXenum ePosition) = 0;

	virtual BOOL	  IFXAPI  IsInitialize() = 0;

	virtual IFXRESULT IFXAPI  GetRawImageBufferSize( U32 *puValue) = 0;

	virtual IFXRESULT IFXAPI  GetImageCodec(IFXCID* m_pCodecCID) = 0;

	virtual IFXRESULT IFXAPI  SetImageCodec(const IFXCID* m_pCodecCID) = 0;

	virtual IFXRESULT IFXAPI  GetImageCodecQuality(U32& uImageCodecQuality) = 0;

	virtual IFXRESULT IFXAPI  SetImageCodecQuality(const U32 uImageCodecQuality) = 0;

	virtual U32		  IFXAPI  GetId() = 0;

	virtual U32		  IFXAPI  GetVersion() = 0;

	virtual IFXRESULT IFXAPI 	PurgeRenderImage() = 0;

	virtual BOOL IFXAPI 	HasAlphaColor() = 0;

	virtual IFXRESULT IFXAPI  GetImageType(IFXTextureObject::Format& rImageType) const = 0;

    virtual IFXRESULT IFXAPI  GetContinuationImageCount(U32& rCount) const = 0;

	virtual IFXRESULT IFXAPI  GetImageCompressionProperties(
							U8 *pBlockCompressionTypeList,
							IFXTextureObject::ChannelType* pImageChannelFlagsList,
							BOOL *pExternalFileReferenceList,
							IFXArray<IFXString*>** ppExternalFileReferenceArrayList)= 0 ;

    virtual IFXRESULT IFXAPI  SetImageCompressionProperties(
							U32 continuationImageCount, U8 *pBlockCompressionTypeList,
							IFXTextureObject::ChannelType* pImageChannelFlagsList,
							BOOL* pExternalFileReferenceList,
							IFXArray<IFXString*>** pExternalFileReferenceArrayList ) = 0;

};

class STextureSourceInfo
{
public:
	IFXString m_name;
	U32 m_width;
	U32 m_height;
	U32 m_size;

	U32	m_imageLoadCount;

	U8  m_imageType;
	U8  m_compressionQuality;

	U8  m_blockCompressionType[IFX_MAX_CONTINUATIONIMAGE_COUNT];

	U8	m_blockChannels[IFX_MAX_CONTINUATIONIMAGE_COUNT];

	IFXCID* m_pCodecCID;
	U32	    m_imageURLCount;
	BOOL    m_keepExternalImagesAtEncoding;

	IFXArray<IFXString*> m_pURLFileNameList[IFX_MAX_CONTINUATIONIMAGE_COUNT];

	U32 m_URLFileLoadedIndex[IFX_MAX_CONTINUATIONIMAGE_COUNT];

	BOOL m_URLFileRef[IFX_MAX_CONTINUATIONIMAGE_COUNT];

	STextureSourceInfo()
	{
		m_name   = L"";
		m_width  = 0;
		m_height = 0;
		m_size   = 0;
		m_imageLoadCount = 1;
		m_imageType = 0;
		m_compressionQuality = 100;
		m_pCodecCID		= NULL;
		m_imageURLCount  = 0;
		m_keepExternalImagesAtEncoding = true;

		U32 i;
		for (i=0; i<IFX_MAX_CONTINUATIONIMAGE_COUNT; i++)
		{
			m_blockCompressionType[i]	= IFXTextureObject::TextureType_Png;
			m_blockChannels[i]          =
				(IFXTextureObject::IFXIMAGECHANNEL_RED|
				IFXTextureObject::IFXIMAGECHANNEL_GREEN|
				IFXTextureObject::IFXIMAGECHANNEL_BLUE);
			m_URLFileLoadedIndex[i]		= (U32)-1;
			m_URLFileRef[i]				= false;
		}
	}

	~STextureSourceInfo ()
	{
		U32 contImage;
		for(contImage = 0; contImage < IFX_MAX_CONTINUATIONIMAGE_COUNT; contImage++ )
		{
			U32 fileInd;
			for( fileInd=0; fileInd < m_pURLFileNameList[contImage].GetNumberElements();fileInd++ )
			{
				IFXString* ptr = (m_pURLFileNameList[contImage])[fileInd];
				IFXDELETE( ptr );
			}
			m_pURLFileNameList[contImage].Clear();
		}
	}

	STextureSourceInfo& operator=(const STextureSourceInfo& src)
	{
		if( this != &src )
		{
			m_name							= src.m_name;
			m_width							= src.m_width;
			m_height						= src.m_height;
			m_size							= src.m_size;
			m_imageLoadCount				= src.m_imageLoadCount;
			m_imageType						= src.m_imageType;
			m_compressionQuality			= src.m_compressionQuality;
			m_pCodecCID						= src.m_pCodecCID;
			m_imageURLCount					= src.m_imageURLCount;
			m_keepExternalImagesAtEncoding	= src.m_keepExternalImagesAtEncoding;

			U32 i;
			for (i =0; i<m_imageLoadCount; i++)
			{
				m_blockCompressionType[i] = src.m_blockCompressionType[i];
				m_blockChannels[i]        = src.m_blockChannels[i];
				m_URLFileLoadedIndex[i]   = src.m_URLFileLoadedIndex[i];
				m_URLFileRef[i]           = src.m_URLFileRef[i];
			}
		}
		return *this;
	}
};

#endif
