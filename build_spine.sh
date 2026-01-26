#!/bin/bash

# build spine static library
mkdir -p obj
clang -c libs/spine-c/spine-c/src/spine/VertexEffect.c -Ilibs/spine-c/spine-c/include -o obj/VertexEffect.o
clang -c libs/spine-c/spine-c/src/spine/Animation.c -Ilibs/spine-c/spine-c/include -o obj/Animation.o
clang -c libs/spine-c/spine-c/src/spine/AnimationState.c -Ilibs/spine-c/spine-c/include -o obj/AnimationState.o
clang -c libs/spine-c/spine-c/src/spine/AnimationStateData.c -Ilibs/spine-c/spine-c/include -o obj/AnimationStateData.o
clang -c libs/spine-c/spine-c/src/spine/Array.c -Ilibs/spine-c/spine-c/include -o obj/Array.o
clang -c libs/spine-c/spine-c/src/spine/Atlas.c -Ilibs/spine-c/spine-c/include -o obj/Atlas.o
clang -c libs/spine-c/spine-c/src/spine/AtlasAttachmentLoader.c -Ilibs/spine-c/spine-c/include -o obj/AtlasAttachmentLoader.o
clang -c libs/spine-c/spine-c/src/spine/Attachment.c -Ilibs/spine-c/spine-c/include -o obj/Attachment.o
clang -c libs/spine-c/spine-c/src/spine/AttachmentLoader.c -Ilibs/spine-c/spine-c/include -o obj/AttachmentLoader.o
clang -c libs/spine-c/spine-c/src/spine/Bone.c -Ilibs/spine-c/spine-c/include -o obj/Bone.o
clang -c libs/spine-c/spine-c/src/spine/BoneData.c -Ilibs/spine-c/spine-c/include -o obj/BoneData.o
clang -c libs/spine-c/spine-c/src/spine/BoundingBoxAttachment.c -Ilibs/spine-c/spine-c/include -o obj/BoundingBoxAttachment.o
clang -c libs/spine-c/spine-c/src/spine/ClippingAttachment.c -Ilibs/spine-c/spine-c/include -o obj/ClippingAttachment.o
clang -c libs/spine-c/spine-c/src/spine/Color.c -Ilibs/spine-c/spine-c/include -o obj/Color.o
clang -c libs/spine-c/spine-c/src/spine/Event.c -Ilibs/spine-c/spine-c/include -o obj/Event.o
clang -c libs/spine-c/spine-c/src/spine/EventData.c -Ilibs/spine-c/spine-c/include -o obj/EventData.o
clang -c libs/spine-c/spine-c/src/spine/extension.c -Ilibs/spine-c/spine-c/include -o obj/extension.o
clang -c libs/spine-c/spine-c/src/spine/IkConstraint.c -Ilibs/spine-c/spine-c/include -o obj/IkConstraint.o
clang -c libs/spine-c/spine-c/src/spine/IkConstraintData.c -Ilibs/spine-c/spine-c/include -o obj/IkConstraintData.o
clang -c libs/spine-c/spine-c/src/spine/Json.c -Ilibs/spine-c/spine-c/include -o obj/Json.o
clang -c libs/spine-c/spine-c/src/spine/MeshAttachment.c -Ilibs/spine-c/spine-c/include -o obj/MeshAttachment.o
clang -c libs/spine-c/spine-c/src/spine/PathAttachment.c -Ilibs/spine-c/spine-c/include -o obj/PathAttachment.o
clang -c libs/spine-c/spine-c/src/spine/PathConstraint.c -Ilibs/spine-c/spine-c/include -o obj/PathConstraint.o
clang -c libs/spine-c/spine-c/src/spine/PathConstraintData.c -Ilibs/spine-c/spine-c/include -o obj/PathConstraintData.o
clang -c libs/spine-c/spine-c/src/spine/PointAttachment.c -Ilibs/spine-c/spine-c/include -o obj/PointAttachment.o
clang -c libs/spine-c/spine-c/src/spine/RegionAttachment.c -Ilibs/spine-c/spine-c/include -o obj/RegionAttachment.o
clang -c libs/spine-c/spine-c/src/spine/Skeleton.c -Ilibs/spine-c/spine-c/include -o obj/Skeleton.o
clang -c libs/spine-c/spine-c/src/spine/SkeletonBinary.c -Ilibs/spine-c/spine-c/include -o obj/SkeletonBinary.o
clang -c libs/spine-c/spine-c/src/spine/SkeletonBounds.c -Ilibs/spine-c/spine-c/include -o obj/SkeletonBounds.o
clang -c libs/spine-c/spine-c/src/spine/SkeletonClipping.c -Ilibs/spine-c/spine-c/include -o obj/SkeletonClipping.o
clang -c libs/spine-c/spine-c/src/spine/SkeletonData.c -Ilibs/spine-c/spine-c/include -o obj/SkeletonData.o
clang -c libs/spine-c/spine-c/src/spine/SkeletonJson.c -Ilibs/spine-c/spine-c/include -o obj/SkeletonJson.o
clang -c libs/spine-c/spine-c/src/spine/Skin.c -Ilibs/spine-c/spine-c/include -o obj/Skin.o
clang -c libs/spine-c/spine-c/src/spine/Slot.c -Ilibs/spine-c/spine-c/include -o obj/Slot.o
clang -c libs/spine-c/spine-c/src/spine/SlotData.c -Ilibs/spine-c/spine-c/include -o obj/SlotData.o
clang -c libs/spine-c/spine-c/src/spine/TransformConstraint.c -Ilibs/spine-c/spine-c/include -o obj/TransformConstraint.o
clang -c libs/spine-c/spine-c/src/spine/TransformConstraintData.c -Ilibs/spine-c/spine-c/include -o obj/TransformConstraintData.o
clang -c libs/spine-c/spine-c/src/spine/Triangulator.c -Ilibs/spine-c/spine-c/include -o obj/Triangulator.o
clang -c libs/spine-c/spine-c/src/spine/VertexAttachment.c -Ilibs/spine-c/spine-c/include -o obj/VertexAttachment.o

llvm-ar rc obj/libspine.a obj/VertexEffect.o obj/Animation.o obj/AnimationState.o obj/AnimationStateData.o obj/Array.o obj/Atlas.o obj/AtlasAttachmentLoader.o obj/Attachment.o obj/AttachmentLoader.o obj/Bone.o obj/BoneData.o obj/BoundingBoxAttachment.o obj/ClippingAttachment.o obj/Color.o obj/Event.o obj/EventData.o obj/extension.o obj/IkConstraint.o obj/IkConstraintData.o obj/Json.o obj/MeshAttachment.o obj/PathAttachment.o obj/PathConstraint.o obj/PathConstraintData.o obj/PointAttachment.o obj/RegionAttachment.o obj/Skeleton.o obj/SkeletonBinary.o obj/SkeletonBounds.o obj/SkeletonClipping.o obj/SkeletonData.o obj/SkeletonJson.o obj/Skin.o obj/Slot.o obj/SlotData.o obj/TransformConstraint.o obj/TransformConstraintData.o obj/Triangulator.o obj/VertexAttachment.o
