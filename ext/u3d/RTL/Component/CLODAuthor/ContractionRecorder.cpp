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
#include "Pair.h"
#include "Vertex.h"
#include "Face.h"
#include "ContractionRecorder.h"
#include "SmallPtrSet.h"

#define VTXIDX(x) ((x) - vpcVertices)
#define CA_EPSILON  0.05f

#define INITIAL_FACE_UPDATES_POOL_SIZE 5000

ContractionRecorder::ContractionRecorder(CLODGenerator::Params *pParams)
{
	m_pParams = pParams;
	IFXAuthorCLODMesh* pMesh = pParams->pMesh;
	U32* pVMap = pParams->pMeshMap->GetPositionMap();
	U32* pFMap = pParams->pMeshMap->GetFaceMap();
	vpcVertices     = 0;
	vpcFaces      = 0;
	numVertexRemovals = 0;
	numFaceRemovals   = 0;
	pMesh->QueryInterface(IID_IFXAuthorCLODAccess, (void**)&outIMesh);
	U32 nv        = outIMesh->GetMaxMeshDesc()->NumPositions;
	numFaceUpdates    = INITIAL_FACE_UPDATES_POOL_SIZE;
	pFaceUpdatePool   = new IFXAuthorFaceUpdate[numFaceUpdates];
	currVertexUpdate  = nv - 1;
	pCLODUpdates      = new IFXAuthorVertexUpdate[nv];

	vertexMap = pVMap;
	faceMap   = pFMap;
	U32 i;
	for ( i = 0; i < outIMesh->GetMaxMeshDesc()->NumFaces; i++)
	{
		faceMap[i] = UNDEFINED_INDEX;
	}
	m_pRemoveIndex = new U32[nv];

	if(pMesh->GetMaxMeshDesc()->NumTexCoords ||
		pMesh->GetMaxMeshDesc()->NumDiffuseColors ||
		pMesh->GetMaxMeshDesc()->NumSpecularColors)
		m_hasTexturesOrColors = TRUE;
	else
		m_hasTexturesOrColors = FALSE;

	outIMesh->GetMaterials(&m_pMaterials);

	m_NumTexLayersUsed = 0;
	U32 m;
	for( m=0; m < outIMesh->GetMaxMeshDesc()->NumMaterials; m++)
		if(m_pMaterials[m].m_uNumTextureLayers > m_NumTexLayersUsed)
			m_NumTexLayersUsed = m_pMaterials[m].m_uNumTextureLayers;

	U32 layer;
	for( layer = 0; layer < m_NumTexLayersUsed; layer++)
	{
		IFXAuthorFace *pFaces;
		outIMesh->GetTexFaces(layer,&pFaces);
		m_TextureLayerFaces[layer] = pFaces;
	}
	outIMesh->GetFaceMaterials(&m_pMaterialFaces);
	outIMesh->GetDiffuseFaces(&m_pDiffuseFaces);
	outIMesh->GetSpecularFaces(&m_pSpecularFaces);
}

ContractionRecorder::~ContractionRecorder()
{

	if (normalsMode == CLODGenerator::TrackSurfaceChanges)
	{
		delete feList;
		delete sortedFeList;
		delete nMap;
	}

	IFXDELETE_ARRAY( pFaceUpdatePool );
	IFXRELEASE( outIMesh );
}

void ContractionRecorder::init ( CLODGenerator::Params *pParams, Vertex* v, Face* f)
{
	normalsMode = pParams->normalsMode;
	meshDamage = pParams->meshDamage;
	vpcVertices     = v;
	vpcFaces      = f;
	F32 cA = pParams->normalsCreaseAngle;

	if (cA < 0.0f) cA = 0.0f;
	if (cA > 180.0f) cA = 180;
	float caRadians = (PIE / 180.0f) * cA;
	normalsCreaseAngle = cosf(caRadians);
	if (fabs(normalsCreaseAngle) < CA_EPSILON)
		normalsCreaseAngle = 0.0f;

	if (normalsMode == CLODGenerator::TrackSurfaceChanges)
	{

		feList = new FaceExamList;
		sortedFeList = new FaceExamList;
		nMap = new NormalMap (outIMesh->GetMaxMeshDesc()->NumNormals);
		IFXVector3 *pNormals;
		outIMesh->GetNormals(&pNormals);
		nMap->insertNormals((IV3D_TAG*)pNormals);
	}
}

U32 ContractionRecorder::recordVerticesInFaceUpdates(SmallPtrSet* updated, IFXAuthorFaceUpdate* faceUpdates,
													 Vertex* keep, Vertex* remove)
{

	U32 fu = 0;
	U32 corner = 0, SetCtx = 0;
	Face* pFace = (Face*)updated->Begin(SetCtx);
	IFXAuthorFace *pFaces;
	outIMesh->GetPositionFaces(&pFaces);
	Vertex *a,*b,*c;

	while(pFace)
	{
		a = pFace->c->getCommonVertex(pFace->a);
		b = pFace->a->getCommonVertex(pFace->b);
		c = pFace->b->getCommonVertex(pFace->c);

		if (a == remove)
			corner = 0;
		if (b == remove)
			corner = 1;
		if (c == remove)
			corner = 2;

		faceUpdates[fu].FaceIndex = pFace->index;
		faceUpdates[fu].Attribute = IFXAuthorFaceUpdate::Position;
		faceUpdates[fu].Corner = corner;
		faceUpdates[fu].DecrValue = VTXIDX(keep);
		faceUpdates[fu].IncrValue = VTXIDX(remove);
		fu++;

		pFaces[pFace->index].corner[corner] = VTXIDX(keep);
		pFace = (Face*)updated->Next(SetCtx);
	}
	return fu;
}

UPTR ContractionRecorder::recordAttributesInFaceUpdates(FacePtrSet* deleted, SmallPtrSet* updated,
													   IFXAuthorFaceUpdate *pFaceUpdate,
													   Vertex *keep, Vertex *remove)
{
	IFXAuthorFaceUpdate *pFirstUpdate = pFaceUpdate;
	U32 i, numLayers, layer, DelMatID, UpMatID, upFaceIndex;
	Vertex *Ua,*Ub,*Uc,*Da,*Db,*Dc;
	U32 updatedCorner=(U32)-1, deletedKeepCorner=(U32)-1, deletedRemoveCorner=(U32)-1;
	BOOL allDone=FALSE, diffuseDone, specularDone, layerDone[IFX_MAX_TEXUNITS];
	IFXAuthorMaterial *pMat;

	U32 SetCtx = 0;
	Face* pUpdatedFace = (Face*) updated->Begin(SetCtx);

	while(pUpdatedFace)
	{
		upFaceIndex = pUpdatedFace->index;
		UpMatID = m_pMaterialFaces[upFaceIndex];
		pMat = &m_pMaterials[UpMatID];

		diffuseDone = FALSE;
		specularDone = FALSE;
		for(i=0; i<m_NumTexLayersUsed; i++) layerDone[i] = FALSE;

		if( pMat->m_uNumTextureLayers  || pMat->m_uDiffuseColors || pMat->m_uSpecularColors )
		{

			Ua = pUpdatedFace->c->getCommonVertex(pUpdatedFace->a);
			Ub = pUpdatedFace->a->getCommonVertex(pUpdatedFace->b);
			Uc = pUpdatedFace->b->getCommonVertex(pUpdatedFace->c);

			U32 DeletedFacesCtx = 0;
			Face* pDeletedFace = (Face*)deleted->Begin(DeletedFacesCtx);

			while(pDeletedFace)
			{
				U32 delFaceIndex = pDeletedFace->index;
				DelMatID = m_pMaterialFaces[delFaceIndex];

				if(DelMatID == UpMatID)
				{

					Da = pDeletedFace->c->getCommonVertex(pDeletedFace->a);
					Db = pDeletedFace->a->getCommonVertex(pDeletedFace->b);
					Dc = pDeletedFace->b->getCommonVertex(pDeletedFace->c);

					if (Da == keep) deletedKeepCorner = 0;
					if (Db == keep) deletedKeepCorner = 1;
					if (Dc == keep) deletedKeepCorner = 2;

					if (Da == remove) deletedRemoveCorner = 0;
					if (Db == remove) deletedRemoveCorner = 1;
					if (Dc == remove) deletedRemoveCorner = 2;

					if (Ua == remove) updatedCorner = 0;
					if (Ub == remove) updatedCorner = 1;
					if (Uc == remove) updatedCorner = 2;

					IFXAuthorFaceUpdate::AttributeType attributeCode;

					numLayers = m_pMaterials[DelMatID].m_uNumTextureLayers;

					allDone = TRUE;
					for(layer = 0; layer < numLayers; layer++)
					{
						if(!layerDone[layer])
						{
							IFXAuthorFace *delFace = &m_TextureLayerFaces[layer][delFaceIndex];
							IFXAuthorFace *upFace  = &m_TextureLayerFaces[layer][upFaceIndex];
							attributeCode = (IFXAuthorFaceUpdate::AttributeType)
								(IFXAuthorFaceUpdate::Tex0 + layer);

							layerDone[layer] = fillUpdateRecord(delFace, upFace,
																upFaceIndex, attributeCode,
																deletedKeepCorner, deletedRemoveCorner, updatedCorner,
																pFaceUpdate);

							if (layerDone[layer])
								pFaceUpdate++;
							else
								allDone = FALSE;
						}
					}
					if(pMat->m_uDiffuseColors && !diffuseDone)
					{
						IFXAuthorFace *delFace = &m_pDiffuseFaces[delFaceIndex];
						IFXAuthorFace *upFace  = &m_pDiffuseFaces[upFaceIndex];
						attributeCode = IFXAuthorFaceUpdate::Diffuse;

						diffuseDone = fillUpdateRecord( delFace, upFace, upFaceIndex, attributeCode,
														deletedKeepCorner, deletedRemoveCorner, updatedCorner,
														pFaceUpdate);
						if (diffuseDone)
							pFaceUpdate++;
						else
							allDone = FALSE;
					}
					if(pMat->m_uSpecularColors && !specularDone)
					{
						IFXAuthorFace *delFace = &m_pSpecularFaces[delFaceIndex];
						IFXAuthorFace *upFace  = &m_pSpecularFaces[upFaceIndex];
						attributeCode = IFXAuthorFaceUpdate::Specular;
						specularDone = fillUpdateRecord(delFace, upFace, upFaceIndex, attributeCode,
														deletedKeepCorner, deletedRemoveCorner, updatedCorner,
														pFaceUpdate);

						if (specularDone)
							pFaceUpdate++;
						else
							allDone = FALSE;
					}

				}

				if (allDone) break;
				pDeletedFace = (Face*)deleted->Next(DeletedFacesCtx);
			}
		}
		pUpdatedFace = (Face*) updated->Next(SetCtx);
	}
	return (pFaceUpdate - pFirstUpdate);
}

BOOL ContractionRecorder::fillUpdateRecord(IFXAuthorFace *delFace, IFXAuthorFace *upFace, U32 upFaceIndex,
										   IFXAuthorFaceUpdate::AttributeType attribute,
										   U32 deletedKeepCorner, U32 deletedRemoveCorner, U32 updatedCorner,
										   IFXAuthorFaceUpdate *pFaceUpdate)
{
	U32 attributeIndexDecr      = delFace->corner[deletedKeepCorner];
	U32 attributeIndexDelRemove = delFace->corner[deletedRemoveCorner];
	U32 attributeIndexIncr      = upFace->corner[updatedCorner];

	if (attributeIndexIncr == attributeIndexDelRemove)
	{

		pFaceUpdate->FaceIndex = upFaceIndex;
		pFaceUpdate->Attribute = attribute;
		pFaceUpdate->Corner    = updatedCorner;
		pFaceUpdate->DecrValue = attributeIndexDecr;
		pFaceUpdate->IncrValue = attributeIndexIncr;

		upFace->corner[updatedCorner] = attributeIndexDecr;
		return TRUE;
	}
	return FALSE;
}

U32 ContractionRecorder::recordNormalUpdate (U32 faceIndex,
											 U32 keepVertex,
											 U32 normalIndex,
											 IFXAuthorFaceUpdate *faceUpdate)
{
	IFXAuthorFace *pFaces, *face;
	outIMesh->GetPositionFaces(&pFaces);
	face = &pFaces[faceIndex];

	IFXAuthorFace *pNormalFaces, *faceAttrib;
	outIMesh->GetNormalFaces(&pNormalFaces);
	faceAttrib = &pNormalFaces[faceIndex];

	U32 decrNormal = normalIndex;
	U32 incrNormal;
	U32 corner = 0;

	if (face->VertexA() == keepVertex)
		corner = 0;
	else if (face->VertexB() == keepVertex)
		corner = 1;
	else if (face->VertexC() == keepVertex)
		corner = 2;

	incrNormal = faceAttrib->corner[corner];

	if (incrNormal == decrNormal)
		return 0;

	faceUpdate->FaceIndex = faceIndex;
	faceUpdate->Attribute = IFXAuthorFaceUpdate::Normal;
	faceUpdate->Corner = corner;
	faceUpdate->DecrValue = decrNormal;
	faceUpdate->IncrValue = incrNormal;

	faceAttrib->corner[corner] = decrNormal;

	return 1;
}

void ContractionRecorder::sortFaceExamList (U32 numFaces)
{
	U32 lastFe = 0;
	BOOL allFacesMarked = FALSE;

	memcpy (&sortedFeList->pFaceExam[lastFe], &feList->pFaceExam[0], sizeof (FaceExam));

	while (!allFacesMarked)
	{
		allFacesMarked = TRUE;
		FaceExam *unMarked = NULL;
		FaceExam *lastSortedFE = &sortedFeList->pFaceExam[lastFe];
		U32 f;
		for ( f = 1; f < numFaces; f++)
		{
			FaceExam *fe = &feList->pFaceExam[f];
			if (!fe->marked)
			{
				unMarked = fe;
				allFacesMarked = FALSE;
				if (adjacentFaceExams(lastSortedFE, fe))
				{
					lastFe++;
					memcpy (&sortedFeList->pFaceExam[lastFe], fe, sizeof (FaceExam));
					fe->marked = TRUE;
					break;
				}
			}
		}

		if (!allFacesMarked && !unMarked->marked)
		{
			lastFe++;
			memcpy (&sortedFeList->pFaceExam[lastFe], unMarked, sizeof (FaceExam));
			unMarked->marked = TRUE;
		}

	}

	IFXASSERT (numFaces == (lastFe+1));
}

void  ContractionRecorder::computeOtherVertices (SmallPtrSet* vertices,
												 SmallPtrSet* updated,
												 Vertex* keep)
{
	U32 SetCtx = 0;
	Face* pFace = (Face*) updated->Begin(SetCtx);
	while(pFace)
	{
		Vertex *v1, *v2;

		v1 = pFace->a->getv1();
		v2 = pFace->a->getv2();
		if (v1 != keep) vertices->Insert (v1);
		if (v2 != keep) vertices->Insert (v2);

		v1 = pFace->b->getv1();
		v2 = pFace->b->getv2();
		if (v1 != keep) vertices->Insert (v1);
		if (v2 != keep) vertices->Insert (v2);

		v1 = pFace->c->getv1();
		v2 = pFace->c->getv2();
		if (v1 != keep) vertices->Insert (v1);
		if (v2 != keep) vertices->Insert (v2);

		pFace = (Face*) updated->Next(SetCtx);
	}
}

#define MAX_NUM_NORMAL_UPDATES  200

U32 ContractionRecorder::recordNormalsInFaceUpdates_NormalNeighborhood(Vertex *keep,
																	   SmallPtrSet *updatedFaces,
																	   IFXAuthorFaceUpdate *faceUpdates,
																	   BOOL smallNormalChange)
{
	U32 usedFaceUpdates = 0;

	SmallPtrSet kvFaces;
	keep->computeFaceSet (kvFaces);
	usedFaceUpdates += recordNormalsInFaceUpdates_CreaseAngle (keep, &kvFaces, normalsCreaseAngle, &faceUpdates[usedFaceUpdates]);

	SmallPtrSet otherVerts;
	computeOtherVertices (&otherVerts, updatedFaces, keep);

	U32 SetCtx = 0;
	Vertex* pVert = (Vertex*)otherVerts.Begin(SetCtx);
	while(pVert)
	{
		SmallPtrSet faces;

		pVert->computeFaceSet (faces);

		if ((usedFaceUpdates + faces.Size()) > numFaceUpdates)
			return usedFaceUpdates;

		usedFaceUpdates += recordNormalsInFaceUpdates_CreaseAngle (pVert, &faces, normalsCreaseAngle, &faceUpdates[usedFaceUpdates]);

		pVert = (Vertex*)otherVerts.Next(SetCtx);
	}
	return usedFaceUpdates;
}

U32 ContractionRecorder::recordNormalsInFaceUpdates_CreaseAngle(Vertex *keep,
																SmallPtrSet *faceSet,
																float tolerance,
																IFXAuthorFaceUpdate *faceUpdates)
{
	U32 numFaces = faceSet->Size();

	if (numFaces == 0)
		return 0;

	if (numFaces > MAX_NUM_FACEEXAMS)
	{
		IFXASSERT (numFaces > MAX_NUM_FACEEXAMS);
		numFaces = MAX_NUM_FACEEXAMS;
	}

	U32 SetCtx = 0;
	Face* pFace = (Face*) faceSet->Begin(SetCtx);
	U32 fe;
	IFXAuthorFace *pFaces;
	outIMesh->GetPositionFaces(&pFaces);
	for (fe = 0; fe < numFaces; fe++)
	{
		FaceExam *faceExam = &feList->pFaceExam[fe];
		U32 index = pFace->index;
		IFXAuthorFace *face = &pFaces[index];

		faceExam->marked = FALSE;

		faceExam->smoothID = 0;
		faceExam->faceIndex = index;
		if (!computeFaceNormal (face, (IFXVector3*) &faceExam->normal))
			faceExam->faceIndex = UNDEFINED_INDEX;

		pFace = (Face*)faceSet->Next(SetCtx);
	}

	sortFaceExamList (numFaces);

	U32 firstFace = 0;
	U32 prevFaceIndex = numFaces - 1;
	U32 nextFaceIndex;
	for ( nextFaceIndex = 0; nextFaceIndex < numFaces; nextFaceIndex++)
	{
		FaceExam *prevFace = &sortedFeList->pFaceExam[prevFaceIndex];
		FaceExam *nextFace = &sortedFeList->pFaceExam[nextFaceIndex];

		if ((prevFace->faceIndex != UNDEFINED_INDEX) && (nextFace->faceIndex != UNDEFINED_INDEX))

		{
			float ca = creaseAngle(prevFace, nextFace);

			IFXASSERT((ca < (1.0f + CA_EPSILON)));
			IFXASSERT((ca > (-1.0f - CA_EPSILON)));

			if (fabs(ca) < CA_EPSILON)
				ca = 0.0f;

			if (ca <= tolerance)
			{
				nextFace->marked = TRUE;
				if (!firstFace)
					firstFace = nextFaceIndex;
			}
		}
		prevFaceIndex = nextFaceIndex;
	}

	IV3D avgNormal = {0.0f, 0.0f, 0.0f};
	U32 numNormals = 0;
	U32 numFaceUpdates = 0;

	for (fe = firstFace; fe < firstFace + numFaces; fe++)
	{
		U32 index = fe % numFaces;
		FaceExam *faceExam = &sortedFeList->pFaceExam[index];

		if (faceExam->faceIndex != UNDEFINED_INDEX)
		{

			if ((faceExam->marked) && (fe != firstFace))
			{

				scalarMultiply3D(&avgNormal, 1.0f / (float) numNormals, &avgNormal);

				unsigned long normalIndex;
				float distance;
				nMap->nearest(&avgNormal, &normalIndex, &distance);

				U32 start = fe - numNormals;
				U32 i;
				for ( i = start; i < fe; i++)
				{
					U32 index = i % numFaces;
					FaceExam *thisFe = &sortedFeList->pFaceExam[index];
					if (thisFe->faceIndex != UNDEFINED_INDEX)
					{
						numFaceUpdates += recordNormalUpdate (thisFe->faceIndex,
							VTXIDX(keep), normalIndex,
							&faceUpdates[numFaceUpdates]);
					}
				}

				avgNormal.x = 0.0f; avgNormal.y = 0.0f; avgNormal.z = 0.0f;
				numNormals = 0;
			}

			add3D(&avgNormal, &faceExam->normal, &avgNormal);
			numNormals++;
		}
	}

	if (numNormals)
	{

		scalarMultiply3D(&avgNormal, 1.0f / (float) numNormals, &avgNormal);

		unsigned long normalIndex;
		float distance;
		nMap->nearest(&avgNormal, &normalIndex, &distance);

		U32 start = fe - numNormals;
		U32 i;
		for ( i = start; i < fe; i++)
		{
			U32 index = i % numFaces;
			FaceExam *thisFe = &sortedFeList->pFaceExam[index];

			if (thisFe->faceIndex != UNDEFINED_INDEX)
			{
				numFaceUpdates += recordNormalUpdate (thisFe->faceIndex,
					VTXIDX(keep), normalIndex,
					&faceUpdates[numFaceUpdates]);
			}
		}
	}

	return numFaceUpdates;
}

void ContractionRecorder::record(Vertex* keep, Vertex* remove,
								 FacePtrSet* deleted, SmallPtrSet* updated)
{
	numVertexRemovals++;

	U32 SetCtx = 0;
	Face* pFace = (Face*)deleted->Begin(SetCtx);

	while(pFace)
	{
		faceMap[pFace->index] = numFaceRemovals++;
		pFace = (Face*)deleted->Next(SetCtx);
	}

	SmallPtrSet kvWithDelFaces;
	SmallPtrSet kvWithOutDelFaces;
	SmallPtrSet kvFaceSet;
	keep->computeFaceSet(kvWithDelFaces);
	SmallPtrSet_Difference (&kvWithDelFaces, deleted, &kvWithOutDelFaces);
	SmallPtrSet_Union (&kvWithOutDelFaces, updated, &kvFaceSet);

	if( ( (updated->Size()*3) + MAX_NUM_NORMAL_UPDATES) > numFaceUpdates)
	{
		delete [] pFaceUpdatePool;
		numFaceUpdates = (updated->Size()*3)+MAX_NUM_NORMAL_UPDATES;
		pFaceUpdatePool = new IFXAuthorFaceUpdate[numFaceUpdates];
	}

	m_pRemoveIndex[currVertexUpdate] = VTXIDX(remove);
	vertexUpdate = &pCLODUpdates[currVertexUpdate--];

	vertexUpdate->NumNewFaces = deleted->Size();
	usedFaceUpdates = 0;

	usedFaceUpdates += recordVerticesInFaceUpdates(updated, &pFaceUpdatePool[usedFaceUpdates], keep, remove);

	if (m_hasTexturesOrColors)
	{

		usedFaceUpdates += recordAttributesInFaceUpdates(deleted, updated,
			&pFaceUpdatePool[usedFaceUpdates], keep, remove);
	}

	vertexUpdate->NumFaceUpdates = usedFaceUpdates;
	IFXASSERT (usedFaceUpdates <= numFaceUpdates);
}

void ContractionRecorder::recordAttribChanges(Vertex *keep,  SmallPtrSet *updated, BOOL smallNormalChange)
{
	if (normalsMode == CLODGenerator::TrackSurfaceChanges)
		usedFaceUpdates += recordNormalsInFaceUpdates_NormalNeighborhood (keep, updated,
		&pFaceUpdatePool[usedFaceUpdates], smallNormalChange);

	vertexUpdate->NumFaceUpdates = usedFaceUpdates;

	vertexUpdate->pFaceUpdates = new IFXAuthorFaceUpdate[usedFaceUpdates];

	memcpy(vertexUpdate->pFaceUpdates, pFaceUpdatePool, sizeof(IFXAuthorFaceUpdate) * usedFaceUpdates);

	IFXASSERT (usedFaceUpdates <= numFaceUpdates);
}

void ContractionRecorder::generateVertexMap()
{

	U32 nv = outIMesh->GetMaxMeshDesc()->NumPositions;
	U32 i;
	for ( i = 0 ; i < nv; i++)
		vertexMap[i] = UNDEFINED_INDEX;

	U32 v;
	for ( v = 0; v < numVertexRemovals; v++)
	{

		unsigned long recordIndex = nv - (numVertexRemovals - v);
		unsigned long newIndex = v;
		unsigned long oldIndex = m_pRemoveIndex[recordIndex];

		IFXASSERT (oldIndex != UNDEFINED_INDEX);

		vertexMap[oldIndex] = newIndex;
	}
}

void ContractionRecorder::generateFaceMap()
{

	U32 maxFaceIndex = numFaceRemovals - 1;

	U32 nf = outIMesh->GetMaxMeshDesc()->NumFaces;
	U32 i;
	for ( i = 0; i < nf; i++)
	{
		if (faceMap[i] != UNDEFINED_INDEX)
			faceMap[i] = maxFaceIndex - faceMap[i];
	}
}

U32* ContractionRecorder::reOrderColors(IFXAuthorFaceUpdate::AttributeType type)
{
	U32 numOrigColors;
	IFXAuthorFace* pFaces;
	U32 *map;

	if(type == IFXAuthorFaceUpdate::Diffuse)
	{
		outIMesh->GetDiffuseFaces(&pFaces);
		numOrigColors = outIMesh->GetMaxMeshDesc()->NumDiffuseColors;
		map = m_pParams->pMeshMap->GetDiffuseMap();
	}
	else
	{
		outIMesh->GetSpecularFaces(&pFaces);
		numOrigColors = outIMesh->GetMaxMeshDesc()->NumSpecularColors;
		map = m_pParams->pMeshMap->GetSpecularMap();
	}

	U32 numColors = 0, numFaces = 0, index;
	U32 i, f, v, corner;

	for (i = 0; i < numOrigColors; i++)
		map[i] = IFX_BAD_INDEX32;

	for (v = 0; v < numVertexRemovals; v++)
	{

		IFXAuthorVertexUpdate *vu = &pCLODUpdates[v];
		int numNew = 0;
		for (f = 0; f < vu->NumNewFaces; f++)
		{
			int newFaceIndex = numFaces + f;
			IFXAuthorFace *faceAttrib = &pFaces[newFaceIndex];

			for(corner = 0; corner<3; corner++)
			{
				index = faceAttrib->corner[corner];
				if (map[index] == IFX_BAD_INDEX32)
				{
					map[index] = numColors++;
					numNew++;
				}
				faceAttrib->corner[corner] = map[index];
			}
		}

		numFaces += vu->NumNewFaces;

		for (f = 0; f < vu->NumFaceUpdates; f++)
		{
			IFXAuthorFaceUpdate *fu = &vu->pFaceUpdates[f];
			if (fu->Attribute == type)
			{

				index = fu->DecrValue;
				if (map[index] == IFX_BAD_INDEX32)
				{
					map[index] = numColors++;
					numNew++;
				}
				fu->DecrValue = map[index];

				index = fu->IncrValue;
				if (map[index] == IFX_BAD_INDEX32)
				{
					map[index] = numColors++;
					numNew++;
				}
				fu->IncrValue = map[index];
			}
		}

		if(type == IFXAuthorFaceUpdate::Diffuse)
			vu->NumNewDiffuseColors = numNew;
		else
			vu->NumNewSpecularColors = numNew;
	}

	IFXVector4 *pNew = new IFXVector4[numColors];
	U32 numOrig, newLocation, n;
	IFXVector4* pOrig;

	if(type == IFXAuthorFaceUpdate::Diffuse)
	{
		numOrig = outIMesh->GetMaxMeshDesc()->NumDiffuseColors;
		outIMesh->GetDiffuseColors(&pOrig);
	}
	else
	{
		numOrig = outIMesh->GetMaxMeshDesc()->NumSpecularColors;
		outIMesh->GetSpecularColors(&pOrig);
	}

	for (n = 0; n < numOrig; n++)
		if ( (newLocation = map[n]) != IFX_BAD_INDEX32)
			pNew[newLocation] = pOrig[n];

	if(type == IFXAuthorFaceUpdate::Diffuse)
		outIMesh->SetDiffuseColorArray(pNew, numColors);
	else
		outIMesh->SetSpecularColorArray(pNew, numColors);

	return map;
}

void ContractionRecorder::reOrderNormals()
{
	U32 nn = outIMesh->GetMaxMeshDesc()->NumNormals;
	U32 *normalMap = m_pParams->pMeshMap->GetNormalMap();
	U32 numNormals = 0;
	U32 numFaces = 0;
	U32 ni;
	U32 corner;

	IFXAuthorFace *pNormalFaces;
	outIMesh->GetNormalFaces(&pNormalFaces);

	U32 i;
	for ( i = 0; i < nn; i++)
		normalMap[i] = (U32)-1;

	U32 v;
	for ( v = 0; v < numVertexRemovals; v++)
	{

		IFXAuthorVertexUpdate *vu = &pCLODUpdates[v];
		int numNewNormals = 0;
		int f;
		for (f = 0; f < vu->NumNewFaces; f++)
		{
			int newFaceIndex = numFaces + f;
			IFXAuthorFace *faceAttrib = &pNormalFaces[newFaceIndex];

			for(corner = 0; corner<3; corner++)
			{
				ni = faceAttrib->corner[corner];
				if (normalMap[ni] == (U32)-1)
				{
					normalMap[ni] = numNormals++;
					numNewNormals++;
				}
				faceAttrib->corner[corner] = normalMap[ni];
			}
		}

		numFaces += vu->NumNewFaces;

		for (f = 0; f < vu->NumFaceUpdates; f++)
		{
			IFXAuthorFaceUpdate *fu = &vu->pFaceUpdates[f];
			if (fu->Attribute == IFXAuthorFaceUpdate::Normal)
			{

				ni = fu->DecrValue;
				if (normalMap[ni] == (U32)-1)
				{
					normalMap[ni] = numNormals++;
					numNewNormals++;
				}
				fu->DecrValue = normalMap[ni];

				ni = fu->IncrValue;
				if (normalMap[ni] == (U32)-1)
				{
					normalMap[ni] = numNormals++;
					numNewNormals++;
				}
				fu->IncrValue = normalMap[ni];
			}
		}

		vu->NumNewNormals = numNewNormals;
	}

	IFXVector3 *pNewNormals = new IFXVector3[numNormals];
	int newLocation;
	U32 numOrigNormals = outIMesh->GetMaxMeshDesc()->NumNormals;
	IFXVector3 *pOrigNormals;
	outIMesh->GetNormals(&pOrigNormals);

	U32 n;
	for ( n = 0; n < numOrigNormals; n++)
		if ((newLocation = normalMap[n]) != -1)
			pNewNormals[newLocation] = pOrigNormals[n];

	outIMesh->SetNormalArray(pNewNormals, numNormals);
}

void ContractionRecorder::reOrderTexCoords()
{
	U32 numInputTexCoords = outIMesh->GetMaxMeshDesc()->NumTexCoords;
	U32 *texCoordMap = m_pParams->pMeshMap->GetTextureMap();
	U32 numTexCoords = 0;
	U32 numFaces = 0;
	U32 ni;
	U32 numLayers, layer, corner;

	U32 i;
	for ( i = 0; i < numInputTexCoords; i++)
		texCoordMap[i] = (U32)-1;

	U32 v;
	for ( v = 0; v < numVertexRemovals; v++)
	{

		IFXAuthorVertexUpdate *vu = &pCLODUpdates[v];
		U32 numNewTexCoords = 0;
		U32 f;
		for (f = 0; f < vu->NumNewFaces; f++)
		{
			U32 newFaceIndex = numFaces + f;
			numLayers = m_pMaterials[ m_pMaterialFaces[newFaceIndex] ].m_uNumTextureLayers;
			for(layer=0; layer<numLayers; layer++)
			{
				IFXAuthorFace *texFace = &m_TextureLayerFaces[layer][newFaceIndex];
				for(corner=0; corner<3; corner++)
				{
					ni = texFace->corner[corner];
					if(ni != IFX_BAD_INDEX32)
					{
						if (texCoordMap[ni] == (U32)-1)
						{
							texCoordMap[ni] = numTexCoords++;
							numNewTexCoords++;
						}
						texFace->corner[corner] = texCoordMap[ni];
					}
				}
			}
		}

		numFaces += vu->NumNewFaces;

		for (f = 0; f < vu->NumFaceUpdates; f++)
		{
			IFXAuthorFaceUpdate *fu = &vu->pFaceUpdates[f];
			if (fu->Attribute >= IFXAuthorFaceUpdate::Tex0)
			{

				ni = fu->DecrValue;
				if (texCoordMap[ni] == (U32)-1)
				{
					texCoordMap[ni] = numTexCoords++;
					numNewTexCoords++;
				}
				fu->DecrValue = texCoordMap[ni];

				ni = fu->IncrValue;
				if (texCoordMap[ni] == (U32)-1)
				{
					texCoordMap[ni] = numTexCoords++;
					numNewTexCoords++;
				}
				fu->IncrValue = texCoordMap[ni];
			}
		}

		vu->NumNewTexCoords = numNewTexCoords;
	}

	IFXVector4 *pNewTexCoords = new IFXVector4[numTexCoords];
	U32 newLocation;
	IFXVector4 *pOrigTexCoords;
	outIMesh->GetTexCoords(&pOrigTexCoords);

	U32 n;
	for ( n = 0; n < numInputTexCoords; n++)
		if ((newLocation = texCoordMap[n]) != (U32)-1)
			pNewTexCoords[newLocation] = pOrigTexCoords[n];

	outIMesh->SetTexCoordArray(pNewTexCoords,numTexCoords);
}

void ContractionRecorder::reOrderIndices()
{

	IFXVector3* pNewVerts = NULL;
	IFXAuthorFace* pNewFaces = NULL;
	U32* pNewFaceMats = NULL;

	if( 0 != numVertexRemovals )
		pNewVerts = new IFXVector3[numVertexRemovals];

	if( 0 != numFaceRemovals )
	{
		pNewFaces = new IFXAuthorFace[numFaceRemovals];
		pNewFaceMats = new U32[numFaceRemovals];
	}

	IFXAuthorFace* pNewNormalFaces = NULL;
	IFXAuthorFace* pNewDiffuseFaces = NULL;
	IFXAuthorFace* pNewSpecularFaces = NULL;

	if(outIMesh->GetMaxMeshDesc()->NumNormals)
		pNewNormalFaces = new IFXAuthorFace[numFaceRemovals];

	if(outIMesh->GetMaxMeshDesc()->NumDiffuseColors)
		pNewDiffuseFaces = new IFXAuthorFace[numFaceRemovals];

	if(outIMesh->GetMaxMeshDesc()->NumSpecularColors)
		pNewSpecularFaces = new IFXAuthorFace[numFaceRemovals];

	IFXAuthorFace** pNewTexFaces = NULL;
	U32 layer;

	if( 0 != m_NumTexLayersUsed )
	{
		pNewTexFaces = new IFXAuthorFace*[m_NumTexLayersUsed];

		if( NULL != pNewTexFaces && 0 != numFaceRemovals )
		{
			for(layer=0; layer<m_NumTexLayersUsed; layer++)
				pNewTexFaces[layer] = new IFXAuthorFace[numFaceRemovals];
		}
	}

	generateVertexMap();

	IFXDELETE_ARRAY( m_pRemoveIndex );

	generateFaceMap();

	U32 numOrigVertices = outIMesh->GetMaxMeshDesc()->NumPositions;
	U32 i;
	for ( i = 0; i < numOrigVertices; i++)
	{
		unsigned long newindex = vertexMap[i];
		unsigned long oldindex = i;

		if (newindex != UNDEFINED_INDEX)
		{
			pNewVerts[newindex] = vpcVertices[oldindex].v;
		}
	}

	U32 *pOrigFaceMats, numOrigFaces = outIMesh->GetMaxMeshDesc()->NumFaces;
	IFXAuthorFace *pOrigFaces, *pOrigNormalFaces=NULL, *pOrigDiffuseFaces=NULL, *pOrigSpecularFaces=NULL;

	outIMesh->GetPositionFaces(&pOrigFaces);
	outIMesh->GetFaceMaterials(&pOrigFaceMats);
	outIMesh->GetNormalFaces(&pOrigNormalFaces);
	outIMesh->GetDiffuseFaces(&pOrigDiffuseFaces);
	outIMesh->GetSpecularFaces(&pOrigSpecularFaces);

	U32 j;
	for ( j = 0; j < numOrigFaces; j++)
	{
		U32 newindex = faceMap[j];
		U32 oldindex = j;

		if (newindex != UNDEFINED_INDEX)
		{
			IFXAuthorFace *f = &pNewFaces[newindex];
			IFXAuthorFace *oldFace = &pOrigFaces[oldindex];

			U32 olda = oldFace->VertexA();
			U32 oldb = oldFace->VertexB();
			U32 oldc = oldFace->VertexC();

			f->VertexA() = vertexMap[olda];
			f->VertexB() = vertexMap[oldb];
			f->VertexC() = vertexMap[oldc];

			pNewFaceMats[newindex]          = pOrigFaceMats[oldindex];
			if(pOrigNormalFaces)
				pNewNormalFaces[newindex]   = pOrigNormalFaces[oldindex];
			if(pOrigDiffuseFaces)
				pNewDiffuseFaces[newindex]  = pOrigDiffuseFaces[oldindex];
			if(pOrigSpecularFaces)
				pNewSpecularFaces[newindex] = pOrigSpecularFaces[oldindex];

			U32 layer;
			for( layer =0; layer<m_NumTexLayersUsed; layer++)
				pNewTexFaces[layer][newindex] = m_TextureLayerFaces[layer][oldindex];
		}
	}

	U32 offSet = currVertexUpdate + 1;
	if(offSet)
	{
		IFXAuthorVertexUpdate* pTempUpdates = NULL;

		if( 0 != numVertexRemovals )
		{
			pTempUpdates = new IFXAuthorVertexUpdate[numVertexRemovals];

			U32 idx;
			for( idx = offSet; idx < numVertexRemovals + offSet; idx++)
				pCLODUpdates[idx].CopyTo(&pTempUpdates[idx-offSet]);

			IFXDELETE_ARRAY( pCLODUpdates );
			pCLODUpdates = pTempUpdates;
		}
	}

	U32 vu;
	for ( vu = 0; vu < numVertexRemovals; vu++)
	{
		IFXAuthorVertexUpdate *vertexUpdate = &pCLODUpdates[vu];

		U32 newIndex;
		IFXAuthorFaceUpdate *faceUpdates = vertexUpdate->pFaceUpdates;
		U32 numFaceUpdates = vertexUpdate->NumFaceUpdates;

		U32 fu;
		for ( fu = 0; fu < numFaceUpdates; fu++)
		{

			newIndex = faceMap[faceUpdates[fu].FaceIndex];
			faceUpdates[fu].FaceIndex = newIndex;

			if (faceUpdates[fu].Attribute == IFXAuthorFaceUpdate::Position)
			{
				U32 oldIndex = faceUpdates[fu].DecrValue;
				newIndex = vertexMap[oldIndex];
				faceUpdates[fu].DecrValue = newIndex;

				oldIndex = faceUpdates[fu].IncrValue;
				newIndex = vertexMap[oldIndex];
				faceUpdates[fu].IncrValue = newIndex;
			}
		}
	}

	outIMesh->SetPositionArray(pNewVerts, numVertexRemovals);
	outIMesh->SetPositionFaces(pNewFaces);
	outIMesh->SetFaceMaterials(pNewFaceMats);

	m_pMaterialFaces = pNewFaceMats;
	outIMesh->SetNormalFaces(pNewNormalFaces);
	outIMesh->SetDiffuseFaces(pNewDiffuseFaces);
	outIMesh->SetSpecularFaces(pNewSpecularFaces);
	for(layer=0; layer<m_NumTexLayersUsed; layer++)
	{
		outIMesh->SetTexFaces(layer,pNewTexFaces[layer]);
		m_TextureLayerFaces[layer] = pNewTexFaces[layer];
	}

	IFXDELETE_ARRAY( pNewTexFaces );

	outIMesh->SetMaxNumFaces(numFaceRemovals);

	if ((normalsMode > CLODGenerator::NoUpdates))
		reOrderNormals();
	if (outIMesh->GetMaxMeshDesc()->NumTexCoords > 0)
		reOrderTexCoords();
	if (outIMesh->GetMaxMeshDesc()->NumDiffuseColors > 0)
		reOrderColors(IFXAuthorFaceUpdate::Diffuse);
	if (outIMesh->GetMaxMeshDesc()->NumSpecularColors > 0)
		reOrderColors(IFXAuthorFaceUpdate::Specular);

	IFXAuthorMeshDesc d = *outIMesh->GetMeshDesc();
	d.NumFaces = 0;
	d.NumPositions = 0;
	d.NumNormals = 0;
	d.NumTexCoords = 0;
	d.NumDiffuseColors = 0;
	d.NumSpecularColors = 0;
	outIMesh->SetMeshDesc(&d);
	outIMesh->SetUpdates(pCLODUpdates);

	outIMesh->SetMinResolution(0);
	outIMesh->SetMaxResolution(numVertexRemovals);
	outIMesh->SetFinalMaxResolution(numVertexRemovals);
	outIMesh->Unlock();
	outIMesh->SetResolution(numVertexRemovals);
}
