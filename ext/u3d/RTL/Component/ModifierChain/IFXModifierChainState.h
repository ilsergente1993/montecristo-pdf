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

#ifndef __IFXMODIFIERCHAINSTATE_H__
#define __IFXMODIFIERCHAINSTATE_H__

#include "IFXArray.h"
#include "IFXMatrix4x4.h"

#include "IFXModifierDataPacketInternal.h"
#include "IFXDidRegistry.h"

class IFXModifierChain;
class IFXModifierChainInternal;
class IFXModifier;
class IFXModifierDataPacket;

#define IFXDIDDEPSEQGROWSIZE 2
struct sElementDependency
{
  sElementDependency() {};
  sElementDependency(U32 in_uEl, U32 in_uDA)
    : uEIndex(in_uEl), uDepAttr(in_uDA)
    { };
  BOOL operator == (const sElementDependency& in_rhs)
    { return in_rhs.uEIndex == uEIndex && in_rhs.uDepAttr == uDepAttr; };

  U32            uEIndex;
  U32            uDepAttr;

};

struct IFXIntraDependencies
{
  IFXIntraDependencies();
  ~IFXIntraDependencies();

  IFXRESULT AddDependentElement(U32 in_DepEl, U32 in_Attr);
  IFXRESULT CopyFrom(IFXIntraDependencies*);
  void CopyTo(IFXIntraDependencies*);

  U32             Size;
  U32             AllocatedSize;
  sElementDependency*  pDepElementsList;

};

class IFXModifierChainState
{
public:
  IFXModifierChainState();
  ~IFXModifierChainState();

  IFXRESULT Initialize( IFXModifierChainInternal* in_pChain,
              IFXModifierChainInternal* in_pPrevChain,
              IFXModifierDataPacketInternal *in_pOverrideDP,
              U32,
              IFXDidRegistry* pDidRegistry);

  U32 NumModifiers()
  {
    return m_NumModifiers - 1;
  };

  IFXRESULT SetModifier(U32, IFXModifier*, BOOL);
  IFXRESULT GetModifier(U32, IFXModifier**);
  IFXRESULT GetModifierDataPacket(U32, IFXModifierDataPacket**);

  IFXModifier* GetModifierNR(U32 in_Idx)
  {
    return m_pDataPacketState[in_Idx].m_pModifier;
  };
  BOOL GetModifierEnabled(U32 in_Idx)
  {
    return m_pDataPacketState[in_Idx].m_Enabled;
  };
  IFXModifierDataPacketInternal* GetDataPacketNR(U32 in_Idx)
  {
    if(in_Idx == PROXY_DATAPACKET_INDEX)
      return m_pDataPacketState[0].m_pDataPacket;
    else
      return m_pDataPacketState[in_Idx].m_pDataPacket;
  };

  IFXModifierDataPacketInternal* GetOutputDataPacketNR()
  {
    return m_pDataPacketState[m_NumModifiers-1].m_pDataPacket;
  };
  IFXModifierDataPacketInternal* GetBaseDataPacketNR()
  {
    return m_pBaseDataPacket!=NULL?m_pBaseDataPacket:m_pDataPacketState->m_pDataPacket;
  };

  IFXModifierDataPacketInternal* GetProxyDataPacketNR()
  {
    return m_pDataPacketState[0].m_pDataPacket;
  };

  IFXModifierChainInternal* GetPrevChainNR()
  {
    return m_pPreviousModifierChain;
  };

  void AttachToPrevChain();
  void DetachFromPrevChain();

  IFXRESULT Build(BOOL in_bReqValidation);

  IFXRESULT Invalidate( U32 inDataElementIndex,
                                         U32 uInModifierIndex );

  IFXRESULT ProcessDependencies( U32 inDataElementIndex,
                                         U32 uInModifierIndex );

  IFXRESULT SetActive();
  IFXRESULT IFXAPI  NotifyActive();

  void SetNeedTime()
  {
    m_bNeedTime = FALSE;
  };
  BOOL GetNeedTime()
  {
    return m_bNeedTime;
  };

  IFXIntraDependencies* GetIntraDeps()
  {
    return m_pDepSeq;
  };

private:
  IFXRESULT BuildProxyDataPacket();
  IFXRESULT Destruct();

  IFXRESULT BuildModifierDataPacket(U32 in_ModIdx, BOOL in_bReqValidation);

  IFXRESULT AddAppendedChainInvSeq();

  IFXRESULT BMDPAddOutputs(U32 in_ModIdx,
                IFXDID** ppOutputs,
                U32 uOutputCount,
                U32* pOutputIndices);

  IFXRESULT BMDPPopulateDataElements(U32 in_ModIdx);

  IFXRESULT BMDPConfigureOutputs(U32 in_ModIdx,
                U32 uOutputCount,
                U32* pOutputIndices);

  IFXRESULT BMDPVerifyInputs(U32 ModIdx,
                IFXModifier* pMod,
                IFXDID** ppOutputs,
                U32 NumOutputs);

  IFXRESULT BMDPConsumeElements(U32 in_ModIdx,
                U32 uOutputIdx,
                U32 in_UnChangedAttrs );

  IFXRESULT BMDPScheduleInvalidations( U32 in_ModIdx,
                U32 uOutputIdx,
                IFXDID* pOutputDid,
                IFXDID** ppInputs,
                U32 uInputCount);

  IFXRESULT BMDPSetOutputDeps(U32 in_ModIdx,
                U32 uOutputIdx,
                IFXDID* pOutputDid,
                IFXDID** ppOutputDependencies,
                U32 uOutputDependencyCount,
                U32* upOutputDependencyAttrs);

  IFXRESULT BMDPScheduleDefaultInvalidations(U32 in_ModIdx);

  U32 GetDidIndex(const IFXDID&, U32);
  U32 AppendDid(const IFXDID&, U32);
  BOOL GrowDids(U32 in_Size);

  IFXRESULT AddDependentElement(U32, U32);

public:

  U32 m_NumModifiers;

  IFXDataPacketState* m_pDataPacketState;

  IFXModifierDataPacketInternal*     m_pBaseDataPacket;

  IFXArray<IFXMatrix4x4>* m_pTransform;
private:

  BOOL m_bNeedTime;

  IFXModifierChainInternal* m_pModChain;
  IFXModifierChainInternal* m_pPreviousModifierChain;

  U32 m_NumDataElements;
  U32 m_NumAllocatedDataElements;
  IFXDidEntry* m_pDids;
  IFXIntraDependencies* m_pDepSeq;

  IFXDidRegistry* m_pDidRegistry;
  U32* m_pTime;

};

#endif
