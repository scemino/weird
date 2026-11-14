@echo off

REM build spine static library
if not exist obj mkdir obj

REM Using cl.exe (MSVC). Replace with clang-cl if using Clang for Windows
cl /c /nologo /Zi /Od libs\spine-c\spine-c\src\spine\VertexEffect.c /Ilibs\spine-c\spine-c\include /Foobj\VertexEffect.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Animation.c /Ilibs\spine-c\spine-c\include /Foobj\Animation.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\AnimationState.c /Ilibs\spine-c\spine-c\include /Foobj\AnimationState.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\AnimationStateData.c /Ilibs\spine-c\spine-c\include /Foobj\AnimationStateData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Array.c /Ilibs\spine-c\spine-c\include /Foobj\Array.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Atlas.c /Ilibs\spine-c\spine-c\include /Foobj\Atlas.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\AtlasAttachmentLoader.c /Ilibs\spine-c\spine-c\include /Foobj\AtlasAttachmentLoader.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Attachment.c /Ilibs\spine-c\spine-c\include /Foobj\Attachment.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\AttachmentLoader.c /Ilibs\spine-c\spine-c\include /Foobj\AttachmentLoader.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Bone.c /Ilibs\spine-c\spine-c\include /Foobj\Bone.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\BoneData.c /Ilibs\spine-c\spine-c\include /Foobj\BoneData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\BoundingBoxAttachment.c /Ilibs\spine-c\spine-c\include /Foobj\BoundingBoxAttachment.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\ClippingAttachment.c /Ilibs\spine-c\spine-c\include /Foobj\ClippingAttachment.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Color.c /Ilibs\spine-c\spine-c\include /Foobj\Color.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Event.c /Ilibs\spine-c\spine-c\include /Foobj\Event.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\EventData.c /Ilibs\spine-c\spine-c\include /Foobj\EventData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\extension.c /Ilibs\spine-c\spine-c\include /Foobj\extension.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\IkConstraint.c /Ilibs\spine-c\spine-c\include /Foobj\IkConstraint.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\IkConstraintData.c /Ilibs\spine-c\spine-c\include /Foobj\IkConstraintData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Json.c /Ilibs\spine-c\spine-c\include /Foobj\Json.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\MeshAttachment.c /Ilibs\spine-c\spine-c\include /Foobj\MeshAttachment.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\PathAttachment.c /Ilibs\spine-c\spine-c\include /Foobj\PathAttachment.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\PathConstraint.c /Ilibs\spine-c\spine-c\include /Foobj\PathConstraint.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\PathConstraintData.c /Ilibs\spine-c\spine-c\include /Foobj\PathConstraintData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\PointAttachment.c /Ilibs\spine-c\spine-c\include /Foobj\PointAttachment.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\RegionAttachment.c /Ilibs\spine-c\spine-c\include /Foobj\RegionAttachment.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Skeleton.c /Ilibs\spine-c\spine-c\include /Foobj\Skeleton.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\SkeletonBinary.c /Ilibs\spine-c\spine-c\include /Foobj\SkeletonBinary.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\SkeletonBounds.c /Ilibs\spine-c\spine-c\include /Foobj\SkeletonBounds.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\SkeletonClipping.c /Ilibs\spine-c\spine-c\include /Foobj\SkeletonClipping.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\SkeletonData.c /Ilibs\spine-c\spine-c\include /Foobj\SkeletonData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\SkeletonJson.c /Ilibs\spine-c\spine-c\include /Foobj\SkeletonJson.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Skin.c /Ilibs\spine-c\spine-c\include /Foobj\Skin.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Slot.c /Ilibs\spine-c\spine-c\include /Foobj\Slot.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\SlotData.c /Ilibs\spine-c\spine-c\include /Foobj\SlotData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\TransformConstraint.c /Ilibs\spine-c\spine-c\include /Foobj\TransformConstraint.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\TransformConstraintData.c /Ilibs\spine-c\spine-c\include /Foobj\TransformConstraintData.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\Triangulator.c /Ilibs\spine-c\spine-c\include /Foobj\Triangulator.obj
cl /c /nologo libs\spine-c\spine-c\src\spine\VertexAttachment.c /Ilibs\spine-c\spine-c\include /Foobj\VertexAttachment.obj

REM Create static library
lib /out:obj\libspine.lib obj\VertexEffect.obj obj\Animation.obj obj\AnimationState.obj obj\AnimationStateData.obj obj\Array.obj obj\Atlas.obj obj\AtlasAttachmentLoader.obj obj\Attachment.obj obj\AttachmentLoader.obj obj\Bone.obj obj\BoneData.obj obj\BoundingBoxAttachment.obj obj\ClippingAttachment.obj obj\Color.obj obj\Event.obj obj\EventData.obj obj\extension.obj obj\IkConstraint.obj obj\IkConstraintData.obj obj\Json.obj obj\MeshAttachment.obj obj\PathAttachment.obj obj\PathConstraint.obj obj\PathConstraintData.obj obj\PointAttachment.obj obj\RegionAttachment.obj obj\Skeleton.obj obj\SkeletonBinary.obj obj\SkeletonBounds.obj obj\SkeletonClipping.obj obj\SkeletonData.obj obj\SkeletonJson.obj obj\Skin.obj obj\Slot.obj obj\SlotData.obj obj\TransformConstraint.obj obj\TransformConstraintData.obj obj\Triangulator.obj obj\VertexAttachment.obj
