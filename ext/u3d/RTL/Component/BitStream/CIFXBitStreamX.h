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
// CIFXBitStreamX.h
//
// DESCRIPTION:
//     Declaration of CIFXBitStreamX class
//*****************************************************************************

#ifndef CIFXBitStreamX_H__
#define CIFXBitStreamX_H__

#include "IFXBitStreamCompressedX.h"
#include "IFXHistogramDynamic.h"
#include "IFXAutoRelease.h"

class CIFXBitStreamX : public IFXBitStreamCompressedX
{
public:

    friend IFXRESULT IFXAPI_CALLTYPE CIFXBitStreamX_Factory( IFXREFIID interfaceId, void** ppInterface );

    U32 IFXAPI 			AddRef ();
	U32 IFXAPI 			Release ();
	IFXRESULT IFXAPI 	QueryInterface ( IFXREFIID interfaceId, void** ppInterface );

	void IFXAPI 	AlignToByteX();
	void IFXAPI 	 AlignTo4ByteX();
	void IFXAPI 	 WriteU8X(U8 Value);
	void IFXAPI 	 WriteU16X(U16 Value);
	void IFXAPI 	 WriteU32X(U32 Value);
	void IFXAPI 	 WriteU64X(U64 Value);
	void IFXAPI 	 WriteI32X(I32 Value);
	void IFXAPI 	 WriteF32X(F32 Value);
	void IFXAPI 	 WriteF64X(F64 Value);
	void IFXAPI 	 WriteIFXStringX(IFXString& rString);
	void IFXAPI 	 ReadU8X(U8& rValue);
	void IFXAPI 	 ReadU16X(U16& rValue);
	void IFXAPI 	 ReadU32X(U32& rValue);
	void IFXAPI 	 ReadU64X(U64& rValue);
	void IFXAPI 	 ReadI32X(I32& rValue);
	void IFXAPI 	 ReadF32X(F32& rValue);
	void IFXAPI 	 ReadF64X(F64& rValue);
	void IFXAPI 	 ReadIFXStringX(IFXString& rString);
    void IFXAPI 	 GetDataBlockX(IFXDataBlockX*& rpBlock);
	void IFXAPI 	 SetDataBlockX(IFXDataBlockX& rBlock);
	U32 IFXAPI 	 GetRemainingBytesX();

	void IFXAPI 	 WriteCompressedU32X(U32 Context, U32 Value);
	void IFXAPI 	 WriteCompressedU16X(U32 Context, U16 Value);
	void IFXAPI 	 WriteCompressedU8X(U32 Context, U8 Value);
	void IFXAPI 	 ReadCompressedU32X(U32 Context, U32& rValue);
	void IFXAPI 	 ReadCompressedU16X(U32 Context, U16& rValue);
	void IFXAPI 	 ReadCompressedU8X(U32 Context, U8& rValue);
	void IFXAPI 	 SetNoCompressionMode(BOOL isNoCompression);
	void IFXAPI 	 SetElephantX(U32 uElephant);

private:

    CIFXBitStreamX();
	virtual	~CIFXBitStreamX();

	void SeekToBit(U32 position);
	void SeekToBitReadOnly(U32 position);

	void GetBitCount(U32& rCount);
	void GetLocal();
	void GetLocalNoCheck();
	void PutLocal();

	void IncrementPosition();
	void IncrementPositionReadOnly();

	void CheckPosition();
	void ReadBit(U32& rValue);
	void WriteBit(U32 uValue);
	IFXFORCEINLINE void SwapBits8(U32& rValue);
	void Read15Bits(U32& rValue);

	void AllocateDataBuffer(U32 uSize);
	void ValidateInput(void* p);
	void FastValidateInput();
	void GetContext(U32 Context, IFXHistogramDynamic*& rpHistogram);

	void WriteSymbol(U32 Context, U32 Value, BOOL& rEscape);
	void WriteSymbolContext8(U32 Value, BOOL& rEscape);
	void WriteSymbolContextStatic(U32 Context, U32 Value, BOOL& rEscape);
	void WriteSymbolContextDynamic(U32 Context, U32 Value, BOOL& rEscape);

	void ReadSymbol(U32 Context, U32& rValue);
	void ReadSymbolContext8(U32& rValue);
	void ReadSymbolContextStatic(U32 Context, U32& rValue);
	void ReadSymbolContextDynamic(U32 Context, U32& rValue);

	U32	m_uRefCount;
	BOOL m_bNoCompression;

	U32 *m_puData;
	U32 m_uDataSize;
	U32 m_uDataPosition;
	U32 m_uDataLocal;
	U32 m_uDataLocalNext;
	U32 m_uDataBitOffset;
	U32 m_uBlockBytes;

	U32 m_uACHigh;
	U32 m_uACCode;
	U32 m_uACLow;
	U32 m_uACUnderflow;
	IFXHistogramDynamic **m_ppACHistogram;
	U32 m_uACContextCount;
	BOOL m_uCompressed;
	U32 m_uElephant;

	static const U32 m_uDataSizeInitial;
	static const U32 m_uDataSizeIncrement;

	static const U32 m_uACHalf;
	static const U32 m_uACQuarter;

	static const U32 m_uACContext8;
	static const U32 m_puSwap8[16];

	static const U32 m_puReadCount[16];
	static const U32 m_puFastNotMask[5];

	static const U32 m_uHalfMask;
	static const U32 m_uNotHalfMask ;
	static const U32 m_uQuarterMask ;
	static const U32 m_uNotThreeQuarterMask ;
#ifdef BSSTAT
	U32 d_puStats[16];
#endif

};

#endif
