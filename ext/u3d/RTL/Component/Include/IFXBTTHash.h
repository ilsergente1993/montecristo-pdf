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

#ifndef IFXBTTHASH_H
#define IFXBTTHASH_H

#include "IFXSceneGraph.h"

IFXDEFINE_GUID(IID_IFXBTTHash,
			   0xe238f14, 0x2cec, 0x453a, 0x8f, 0x60, 0xf, 0x63, 0xa3, 0x88, 0x9, 0x53);

#define IFX_E_HASHMAPU32_ID_NOT_FOUND \
	MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_CORE_SERVICES, 0x00100 )

class IFXBTTHash : public IFXUnknown
{
public:

	class IFXBTTHashEntry
	{
	public:

		IFXBTTHashEntry()
		{
			blockType = 0;
			paletteType = IFXSceneGraph::NUMBER_OF_PALETTES;
			flags = 0;
		}

		IFXBTTHashEntry( U32      in_blockType,
			IFXSceneGraph::EIFXPalette in_paletteType,
			U32      in_flags,
			const IFXCID*  in_decoderCID )

		{
			blockType = in_blockType;
			paletteType = in_paletteType;
			flags = in_flags;
			decoderCID = *in_decoderCID;
		}

		~IFXBTTHashEntry()
		{
			if ( flags & NEWBLOCKTYPE )
			{
			}
		}

		IFXRESULT IFXAPI Initialize()
		{
			return IFX_OK;
		}

		U32 blockType;
		IFXSceneGraph::EIFXPalette paletteType;
		U32 flags;
		IFXCID decoderCID;
	};

	enum EIFXBTTFlags
	{
		CONTINUATION  = 1<<0,
		CHAIN     = 1<<1,
		NEWBLOCKTYPE  = 1<<2,
		ALL       = 0xFFFFFFFF
	};

	virtual IFXRESULT IFXAPI  Initialize () = 0 ;
	virtual IFXRESULT IFXAPI  Initialize (
									U32	uHashSize,
									U32 numEntries,
				 const IFXBTTHashEntry* pEntryList ) = 0 ;

	virtual IFXRESULT IFXAPI  Add  ( const IFXBTTHashEntry* pEntry ) = 0 ;
	virtual IFXRESULT IFXAPI  Delete ( U32 ukey ) = 0 ;
	virtual IFXRESULT IFXAPI  Find   ( U32 ukey, IFXBTTHashEntry* pEntry ) = 0 ;
};

#endif
