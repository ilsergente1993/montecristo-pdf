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

#ifndef IFXBONESMANAGER_H
#define IFXBONESMANAGER_H

class IFXMeshGroup;
class IFXMeshGroup_Character;
class IFXMeshFactory;
class IFXVertexMapGroup;
class IFXMotionMixer;
class IFXCharacter;
class IFXTransform;
class IFXBlendParam;

typedef void (*IFXProgressCB)(const char *pText);

typedef float (*IFXGetTimerCB)(void);

class IFXBonesManager
{
public:
	virtual ~IFXBonesManager() {}
	enum BooleanProperty
	{

		ShowBones,
		ShowBoneNames,
		ShowImplants,
		ShowGrid,
		ShowWorldAxes,
		ShowAxes,
		ShowJoints,
		ShowCylinders,
		ShowConstraints,
		ShowWeights,
		ShowAllWeights,
		ShowEffectors,
		ShowBoneLinks,
		ShowVertices,
		ShowNormals,

		AntiAliasLine,
		ApplyIK,
		LimitAngVelocity,
		ReferenceLock,
		RootLock,
		RootClearTranslate,
		RootClearRotate,
		NoDeform,
		Renormalize,
		IKIncremental,
		TimerUpdate,

		CLODLimited,
		AutoTranslationX,
		AutoTranslationY,
		AutoTranslationZ,
		AutoRotationX,
		AutoRotationY,
		AutoRotationZ,
		AutoScaleX,
		AutoScaleY,
		AutoScaleZ,
		AutoBlend,

		LoadJustWeights,
		CreateBoneLinks,
		RegenerateWeights,
		RemoveRogueWeights,
		SmoothWeights,
		SmoothWeld,
		PrepareForSave,

		AutoJoint,
		AutoLink,
		ForTip,
		IsInfluential,
		MaxBoolean };

	enum IntegerProperty
	{

		SelectBone,
		NumberOfBones,
		DefaultBoneLinks,
		ShowSingleMesh,
		VertexCycle,

		VertexCycles,
		IKIterations,

		NumBoneLinks,
		MaxInteger };

	enum FloatProperty
	{
		Time,
		MinTime,
		MaxTime,
		BoneWidthScale,
		BoneMaxWidth,
		GridSize,
		AxisLength,
		WorldAxisLength,
		MaxAngVelocity,
		BlendFraction,
		BlendStartTime,

		ReachingLimit,

		ModelSize,
		SmoothThreshold,
		WeldMax,

		LinkLength,
		JointCenterY,
		JointCenterZ,
		JointScaleY,
		JointScaleZ,
		MaxFloat };

	enum TimedItem {
		TimeFrame,
		TimeRenderInfo,
		TimeOutside,
		TimeAllAnim,
		TimeMotion,
		TimeLastMotion,
		TimeBlend,
		TimeIK,
		TimeLinkRecalc,
		TimeBoneCache,
		TimeDeformation,
		TimeRenormalize,
		NumTimedItems };

	virtual IFXRESULT IFXAPI	UpdateReferencePositions() =0;

	virtual	IFXRESULT IFXAPI 	SetBool(BooleanProperty prop, bool set) =0;

	virtual	IFXRESULT IFXAPI 	GetBool(BooleanProperty prop, bool *pGet) =0;

	virtual	IFXRESULT IFXAPI 	SetInteger(IntegerProperty prop, I32 set) =0;

	virtual	IFXRESULT IFXAPI 	GetInteger(IntegerProperty prop,I32 *pGet) =0;

	virtual	IFXRESULT IFXAPI 	SetFloat(FloatProperty prop, F32 set) =0;

	virtual	IFXRESULT IFXAPI 	GetFloat(FloatProperty prop, F32 *pGet) =0;

	virtual	IFXRESULT IFXAPI 	InitMesh(IFXMeshGroup *pMeshGrp,
										 IFXVertexMapGroup *pVertexMapGroup) =0;

	virtual IFXRESULT IFXAPI UpdateMesh(
		IFXMeshGroup *pIn, IFXMeshGroup **ppOut) =0;

	virtual	IFXRESULT IFXAPI DeformMesh(IFXMeshGroup *pIn,
										IFXMeshGroup **ppOut)=0;

	virtual	IFXRESULT IFXAPI Reset(void) =0;

	virtual	IFXRESULT IFXAPI ResetUnshared(void) =0;

	virtual	IFXRESULT IFXAPI SetMeshFactory(IFXMeshFactory *pSet)			=0;

	virtual	IFXRESULT IFXAPI PrepareBones(void)								=0;

	virtual	IFXRESULT IFXAPI GetBoneIndex(IFXString bonename,I32 *pBoneId)	=0;

	virtual	IFXRESULT IFXAPI GetBoneName(I32 boneId, IFXString *pBoneName)=0;

	virtual	IFXRESULT IFXAPI SelectMotionMixer(IFXMotionMixer *pSelect)		=0;

	virtual	IFXRESULT IFXAPI BlendToMotionMixer(
		IFXMotionMixer *pNext,
		const IFXBlendParam *pBlendParam) =0;

	virtual	IFXRESULT IFXAPI CreateIKChain(I32 baseBoneId, I32 endBoneId) =0;

	virtual	IFXRESULT IFXAPI GetRootClearance(IFXTransform *pTransform) =0;

	virtual	IFXRESULT IFXAPI SetAutoTranslate(const IFXVector3& rVector,
											  bool last)=0;

	virtual	IFXRESULT IFXAPI SetAutoRotate(const IFXQuaternion& rQuaternion,
										   bool last) =0;

	virtual	IFXRESULT IFXAPI SetAutoScale(const IFXVector3& rVector,
										  bool last)=0;

	virtual	IFXRESULT IFXAPI AddToAutoTranslate(const IFXVector3& rAddVector,
											bool last) =0;

	virtual	IFXRESULT IFXAPI AddToAutoRotate(
		const IFXQuaternion &rAddQuaternion,
		bool last)	=0;

	virtual	IFXRESULT IFXAPI AddToAutoScale(const IFXVector3 &rAddVector,
											bool last) =0;

	virtual IFXRESULT IFXAPI GetMotionMixer(U32 index,
											IFXMotionMixer **ppMotionMixer)=0;

	virtual	IFXRESULT IFXAPI GetCharacter(IFXCharacter **ppCharacter) =0;

	virtual	IFXRESULT IFXAPI SetProgressCallback(IFXProgressCB progressCB) =0;

	virtual	IFXRESULT IFXAPI SetGetTimerCallback(IFXGetTimerCB getTimerCB) =0;

	virtual	IFXRESULT IFXAPI GetTimedPeriod(TimedItem prop,F32 *pGet) =0;

	virtual	void IFXAPI ReplaceCharacter(IFXMeshGroup_Character *pSet) =0;
};

#endif
