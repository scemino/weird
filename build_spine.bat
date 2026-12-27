@echo off

REM build spine static library
if not defined SPINE_DIR set "SPINE_DIR=libs\spine-c"
if "%SPINE_DIR%"=="" set "SPINE_DIR=libs\spine-c"
set "spine_root=%SPINE_DIR%"
if exist "%SPINE_DIR%\spine-c\include\spine\Skeleton.h" set "spine_root=%SPINE_DIR%\spine-c"
if not exist obj mkdir obj

REM Using cl.exe (MSVC). Replace with clang-cl if using Clang for Windows
cl /c /nologo /Zi /Od %spine_root%\src\spine\VertexEffect.c /I%spine_root%\include /Foobj\VertexEffect.obj
cl /c /nologo %spine_root%\src\spine\Animation.c /I%spine_root%\include /Foobj\Animation.obj
cl /c /nologo %spine_root%\src\spine\AnimationState.c /I%spine_root%\include /Foobj\AnimationState.obj
cl /c /nologo %spine_root%\src\spine\AnimationStateData.c /I%spine_root%\include /Foobj\AnimationStateData.obj
cl /c /nologo %spine_root%\src\spine\Array.c /I%spine_root%\include /Foobj\Array.obj
cl /c /nologo %spine_root%\src\spine\Atlas.c /I%spine_root%\include /Foobj\Atlas.obj
cl /c /nologo %spine_root%\src\spine\AtlasAttachmentLoader.c /I%spine_root%\include /Foobj\AtlasAttachmentLoader.obj
cl /c /nologo %spine_root%\src\spine\Attachment.c /I%spine_root%\include /Foobj\Attachment.obj
cl /c /nologo %spine_root%\src\spine\AttachmentLoader.c /I%spine_root%\include /Foobj\AttachmentLoader.obj
cl /c /nologo %spine_root%\src\spine\Bone.c /I%spine_root%\include /Foobj\Bone.obj
cl /c /nologo %spine_root%\src\spine\BoneData.c /I%spine_root%\include /Foobj\BoneData.obj
cl /c /nologo %spine_root%\src\spine\BoundingBoxAttachment.c /I%spine_root%\include /Foobj\BoundingBoxAttachment.obj
cl /c /nologo %spine_root%\src\spine\ClippingAttachment.c /I%spine_root%\include /Foobj\ClippingAttachment.obj
cl /c /nologo %spine_root%\src\spine\Color.c /I%spine_root%\include /Foobj\Color.obj
cl /c /nologo %spine_root%\src\spine\Event.c /I%spine_root%\include /Foobj\Event.obj
cl /c /nologo %spine_root%\src\spine\EventData.c /I%spine_root%\include /Foobj\EventData.obj
cl /c /nologo %spine_root%\src\spine\extension.c /I%spine_root%\include /Foobj\extension.obj
cl /c /nologo %spine_root%\src\spine\IkConstraint.c /I%spine_root%\include /Foobj\IkConstraint.obj
cl /c /nologo %spine_root%\src\spine\IkConstraintData.c /I%spine_root%\include /Foobj\IkConstraintData.obj
cl /c /nologo %spine_root%\src\spine\Json.c /I%spine_root%\include /Foobj\Json.obj
cl /c /nologo %spine_root%\src\spine\MeshAttachment.c /I%spine_root%\include /Foobj\MeshAttachment.obj
cl /c /nologo %spine_root%\src\spine\PathAttachment.c /I%spine_root%\include /Foobj\PathAttachment.obj
cl /c /nologo %spine_root%\src\spine\PathConstraint.c /I%spine_root%\include /Foobj\PathConstraint.obj
cl /c /nologo %spine_root%\src\spine\PathConstraintData.c /I%spine_root%\include /Foobj\PathConstraintData.obj
cl /c /nologo %spine_root%\src\spine\PointAttachment.c /I%spine_root%\include /Foobj\PointAttachment.obj
cl /c /nologo %spine_root%\src\spine\RegionAttachment.c /I%spine_root%\include /Foobj\RegionAttachment.obj
cl /c /nologo %spine_root%\src\spine\Skeleton.c /I%spine_root%\include /Foobj\Skeleton.obj
cl /c /nologo %spine_root%\src\spine\SkeletonBinary.c /I%spine_root%\include /Foobj\SkeletonBinary.obj
cl /c /nologo %spine_root%\src\spine\SkeletonBounds.c /I%spine_root%\include /Foobj\SkeletonBounds.obj
cl /c /nologo %spine_root%\src\spine\SkeletonClipping.c /I%spine_root%\include /Foobj\SkeletonClipping.obj
cl /c /nologo %spine_root%\src\spine\SkeletonData.c /I%spine_root%\include /Foobj\SkeletonData.obj
cl /c /nologo %spine_root%\src\spine\SkeletonJson.c /I%spine_root%\include /Foobj\SkeletonJson.obj
cl /c /nologo %spine_root%\src\spine\Skin.c /I%spine_root%\include /Foobj\Skin.obj
cl /c /nologo %spine_root%\src\spine\Slot.c /I%spine_root%\include /Foobj\Slot.obj
cl /c /nologo %spine_root%\src\spine\SlotData.c /I%spine_root%\include /Foobj\SlotData.obj
cl /c /nologo %spine_root%\src\spine\TransformConstraint.c /I%spine_root%\include /Foobj\TransformConstraint.obj
cl /c /nologo %spine_root%\src\spine\TransformConstraintData.c /I%spine_root%\include /Foobj\TransformConstraintData.obj
cl /c /nologo %spine_root%\src\spine\Triangulator.c /I%spine_root%\include /Foobj\Triangulator.obj
cl /c /nologo %spine_root%\src\spine\VertexAttachment.c /I%spine_root%\include /Foobj\VertexAttachment.obj

REM Create static library
lib /out:obj\libspine.lib obj\VertexEffect.obj obj\Animation.obj obj\AnimationState.obj obj\AnimationStateData.obj obj\Array.obj obj\Atlas.obj obj\AtlasAttachmentLoader.obj obj\Attachment.obj obj\AttachmentLoader.obj obj\Bone.obj obj\BoneData.obj obj\BoundingBoxAttachment.obj obj\ClippingAttachment.obj obj\Color.obj obj\Event.obj obj\EventData.obj obj\extension.obj obj\IkConstraint.obj obj\IkConstraintData.obj obj\Json.obj obj\MeshAttachment.obj obj\PathAttachment.obj obj\PathConstraint.obj obj\PathConstraintData.obj obj\PointAttachment.obj obj\RegionAttachment.obj obj\Skeleton.obj obj\SkeletonBinary.obj obj\SkeletonBounds.obj obj\SkeletonClipping.obj obj\SkeletonData.obj obj\SkeletonJson.obj obj\Skin.obj obj\Slot.obj obj\SlotData.obj obj\TransformConstraint.obj obj\TransformConstraintData.obj obj\Triangulator.obj obj\VertexAttachment.obj
