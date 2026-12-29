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

#ifndef __IFXSHADERLITTEXTURE_H__
#define __IFXSHADERLITTEXTURE_H__

#include "IFXUnknown.h"
#include "IFXShader.h"
class IFXSceneGraph;

#define IFX_SHADERLITTEXTURE_PRIORITY_FACTOR 4

#define IFX_TEXTURE_REPEAT_1 0x01
#define IFX_TEXTURE_REPEAT_2 0x02

IFXDEFINE_GUID(IID_IFXShaderLitTexture,
0x90656a62, 0x366, 0x11d4, 0x89, 0x5, 0x44, 0x45, 0x53, 0x54, 0x0, 0x0);

class IFXShaderLitTexture : virtual public IFXShader
{
public:
	enum Flags
	{
		MATERIAL    = (1<<0),
		USEDIFFUSE  = (1<<1),
		FLAT        = (1<<2),
		WIRE        = (1<<3),
		POINT       = (1<<4)
	};

	enum BlendFunction
	{
		MULTIPLY = IFX_MODULATE,
		ADD = IFX_ADD,
		REPLACE = IFX_SELECT_ARG0,
		BLEND = IFX_INTERPOLATE
	};

	enum BlendSource
	{
		ALPHA = 0,
		CONSTANT
	};

	enum TextureMode
	{
		TM_NONE,
		TM_PLANAR,
		TM_CYLINDRICAL,
		TM_SPHERICAL,
		TM_REFLECTION,

#ifdef SPEC_COVERS_CUBE_MAPS
		TM_LOCALPOSITION,
		TM_LOCALNORMAL,
		TM_LOCALREFLECTION,
		TM_WORLDPOSITION,
		TM_WORLDNORMAL,
		TM_WORLDREFLECTION,
		TM_VIEWPOSITION,
		TM_VIEWNORMAL,
		TM_VIEWREFLECTION,
#endif

		TM_NUM_MODES
	};

	virtual       U32       IFXAPI GetChannels(                                 )=0;

	virtual        IFXRESULT IFXAPI SetChannels(            U32  uInEnabledFlags )=0;

	virtual U32 IFXAPI GetFlags() = 0;

	virtual IFXRESULT IFXAPI SetFlags(U32 uInEnabledFlags) = 0;

	virtual       U32       IFXAPI GetAlphaTextureChannels(                     )=0;

	virtual        IFXRESULT IFXAPI SetAlphaTextureChannels( U32  uInEnabledFlags )=0;

	virtual       U32       IFXAPI GetMaterialID(                               )=0;

	virtual       IFXRESULT IFXAPI SetMaterialID(          U32  uInMaterialID   )=0;

	virtual IFXRenderBlend&	 IFXAPI GetRenderBlend(							  )=0;

	virtual		   BOOL		 IFXAPI GetAlphaTestEnabled(						  )=0;

	virtual		   IFXRESULT IFXAPI SetAlphaTestEnabled(    BOOL bInEnabled      )=0;

	virtual		   BOOL		 IFXAPI GetLightingEnabled(						  )=0;

	virtual		   IFXRESULT IFXAPI SetLightingEnabled(	 BOOL bInEnabled	  )=0;

	virtual	IFXRenderMaterial& IFXAPI GetRenderMaterial(						  )=0;

	virtual       IFXRESULT IFXAPI GetTextureID(           U32  uInLayer,
	                                                 U32* puOutID         )=0;

	virtual       IFXRESULT IFXAPI SetTextureID(           U32  uInLayer,
	                                                 U32  uInID           )=0;

	virtual       IFXRESULT IFXAPI GetTextureIntensity(    U32  uInLayer,
	                                                 F32* pfOutIntensity  )=0;

	virtual       IFXRESULT IFXAPI SetTextureIntensity(    U32  uInLayer,
	                                                 F32  fInIntensity    )=0;

	virtual       IFXRESULT IFXAPI GetBlendFunction(       U32 uInLayer,
	                                                 BlendFunction* peOut )=0;

	virtual       IFXRESULT IFXAPI SetBlendFunction(       U32 uInLayer,
	                                                 BlendFunction eInFn  )=0;

	virtual       IFXRESULT IFXAPI GetBlendSource(         U32 uInLayer,
	                                                 BlendSource* peOut   )=0;

	virtual       IFXRESULT IFXAPI SetBlendSource(         U32 uInLayer,
	                                                 BlendSource eIn      )=0;

	virtual       IFXRESULT IFXAPI GetBlendConstant(       U32 uInLayer,
	                                                 F32* pfOutConstant )=0;

	virtual       IFXRESULT IFXAPI SetBlendConstant(       U32 uInLayer,
	                                                 F32 fInConstant )=0;

	virtual       IFXRESULT IFXAPI GetTextureMode(         U32 uInLayer,
	                                                 TextureMode* peOut   )=0;

	virtual       IFXRESULT IFXAPI SetTextureMode(         U32 uInLayer,
	                                                 TextureMode  eInMode )=0;

	virtual       IFXRESULT IFXAPI GetTextureTransform(    U32 uInLayer,
	                                         IFXMatrix4x4** ppmOutTextureTransform )=0;

	virtual       IFXRESULT IFXAPI SetTextureTransform(    U32 uInLayer,
	                                         IFXMatrix4x4* pmInTextureTransform  )=0;

	virtual       IFXRESULT IFXAPI GetWrapTransform(       U32 uInLayer,
	                                         IFXMatrix4x4** ppmOutWrapTransform )=0;

	virtual       IFXRESULT IFXAPI SetWrapTransform(       U32 uInLayer,
	                                         IFXMatrix4x4* pmInWrapTransform  )=0;

	virtual       IFXRESULT IFXAPI GetTextureRepeat(         U32 uInLayer,
	                                         U8* puOutTextureRepeat   )=0;

	virtual       IFXRESULT IFXAPI SetTextureRepeat(         U32 uInLayer,
	                                         U8  uInTextureRepeat )=0;

	virtual       BOOL IFXAPI GetUseDiffuse( void )=0;

	virtual void IFXAPI SetUseDiffuse( BOOL bUseDiffuse )=0;

	virtual IFXRESULT IFXAPI SetInvertTexTransforms(BOOL bInvert)=0;

	virtual BOOL      IFXAPI GetInvertTexTransforms() const=0;

	virtual IFXRESULT IFXAPI SetDrawFaces(BOOL bEnable)	=0;

	virtual BOOL	  IFXAPI GetDrawFaces()				=0;

	virtual IFXRESULT IFXAPI SetDrawLines(BOOL bEnable)	=0;

	virtual BOOL	  IFXAPI GetDrawLines()				=0;
};

#endif
