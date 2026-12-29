# Montecristo's changes to the U3D library

This folder contains Intel Corporation's U3D library (Apache License 2.0, text in [`COPYING`](COPYING) and in `licenses/Apache-2.0.txt`), **modified** for Montecristo since 9 September 2026. As required by the Apache License 2.0, §4(b), this file states that the files listed below have been changed. The original copyright and licence headers are kept in every file.

## What was changed

- **Decoder fixes:** input checks found by fuzzing (0 crashes and 0 hangs on the corpus), decode errors returned instead of crashing, a use-after-free at shutdown, colours and sizes of referenced files, proprietary blocks with absurd chain positions skipped. On 30 November 2026: a stack overflow in the CLOD modifier on 64-bit systems, bones whose parent is missing, limits on declared line-set sizes, on bone weight and animation key frame counts and on new block type declarations.
- **Referenced files (FileReference):** loaded only from the PDF's folder, with safety constraints (new file `RTL/Component/Include/IFXSafeFileURL.h`).
- **Build:** `CMakeLists.txt` partly rewritten; the decoder is built as a static library (`u3d_decoder`) inside `u3d_worker_helper`; on Windows the per-module symbols are renamed by the new `u3d_rename_module_symbols.cmake`.
- **Files removed:** the IDTF converter (`IDTF/`, `libIDTF/`), the sample programs (`Samples/SampleCode`), the documentation other than the licences, the autotools files.
- **In Montecristo's public repository**, comments are also **removed** from every C/C++ and CMake file in this folder, except copyright and licence notices.

## Files changed since the imported version

```
.gitignore
CMakeLists.txt
u3d_rename_module_symbols.cmake                (new)
RTL/Component/BitStream/CIFXBitStreamX.cpp
RTL/Component/BitStream/CIFXBitStreamX.h
RTL/Component/Bones/CIFXAnimationModifier.cpp
RTL/Component/Bones/CIFXSkeleton.cpp
RTL/Component/Bones/IFXMixerQueueImpl.cpp
RTL/Component/Bones/IFXMotion.cpp
RTL/Component/CLODAuthor/CIFXSetAdjacencyX.cpp
RTL/Component/Generators/CLOD/CIFXAuthorMesh.cpp
RTL/Component/Generators/CLOD/CIFXCLODModifier.cpp
RTL/Component/Generators/Glyph2D/CIFXGlyph2DModifier.cpp
RTL/Component/Generators/LineSet/CIFXAuthorLineSet.cpp
RTL/Component/Generators/PointSet/CIFXAuthorPointSet.cpp
RTL/Component/Importing/CIFXAuthorCLODDecoder.cpp
RTL/Component/Importing/CIFXAuthorCLODDecoder_P.cpp
RTL/Component/Importing/CIFXAuthorCLODDecoder_S.cpp
RTL/Component/Importing/CIFXBlockReaderX.cpp
RTL/Component/Importing/CIFXBoneWeightsModifierDecoder.cpp
RTL/Component/Importing/CIFXInternetReadBufferX.cpp
RTL/Component/Importing/CIFXLineSetDecoder.cpp
RTL/Component/Importing/CIFXLoadManager.cpp
RTL/Component/Importing/CIFXLoadManager.h
RTL/Component/Importing/CIFXMotionDecoder.cpp
RTL/Component/Importing/CIFXPointSetDecoder.cpp
RTL/Component/Importing/CIFXShadingModifierDecoder.cpp
RTL/Component/Importing/IFXImporting.cpp
RTL/Component/Importing/IFXModifierBaseDecoder.cpp
RTL/Component/Include/IFXBitStreamX.h
RTL/Component/Include/IFXSafeFileURL.h         (new)
RTL/Component/Include/IFXSmartPtr.h
RTL/Component/Include/IFXVoidStar.h
RTL/Component/ModifierChain/CIFXModifier.cpp
RTL/Component/ModifierChain/CIFXModifierChain.cpp
RTL/Component/ModifierChain/IFXModifierChainState.cpp
RTL/Component/SceneGraph/CIFXModel.cpp
RTL/Component/SceneGraph/CIFXMotionResource.cpp
RTL/Component/SceneGraph/CIFXNode.cpp
RTL/Component/SceneGraph/CIFXShaderList.cpp
RTL/Component/SceneGraph/CIFXView.cpp
RTL/Component/Scheduling/CIFXTimeManager.cpp
RTL/Component/Scheduling/IFXScheduling.cpp
RTL/Component/Texture/CIFXImageTools.cpp
RTL/Component/Texture/CIFXImageTools.h
RTL/Component/Texture/CIFXTextureObject.cpp
RTL/Kernel/DataTypes/IFXString.cpp
RTL/Kernel/IFXCom/CIFXComponentManager.cpp
RTL/Kernel/IFXCom/CIFXPluginProxy.cpp
RTL/Kernel/IFXCom/IFXCom.cpp
RTL/Kernel/Include/IFXResult.h
```
