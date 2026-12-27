#!/bin/bash

# build spine static library
spine_root=${SPINE_DIR:-libs/spine-c}
if [ -d "$spine_root/spine-c/include/spine" ]; then spine_root="$spine_root/spine-c"; fi
mkdir -p obj
clang -c $spine_root/src/spine/VertexEffect.c -I$spine_root/include -o obj/VertexEffect.o
clang -c $spine_root/src/spine/Animation.c -I$spine_root/include -o obj/Animation.o
clang -c $spine_root/src/spine/AnimationState.c -I$spine_root/include -o obj/AnimationState.o
clang -c $spine_root/src/spine/AnimationStateData.c -I$spine_root/include -o obj/AnimationStateData.o
clang -c $spine_root/src/spine/Array.c -I$spine_root/include -o obj/Array.o
clang -c $spine_root/src/spine/Atlas.c -I$spine_root/include -o obj/Atlas.o
clang -c $spine_root/src/spine/AtlasAttachmentLoader.c -I$spine_root/include -o obj/AtlasAttachmentLoader.o
clang -c $spine_root/src/spine/Attachment.c -I$spine_root/include -o obj/Attachment.o
clang -c $spine_root/src/spine/AttachmentLoader.c -I$spine_root/include -o obj/AttachmentLoader.o
clang -c $spine_root/src/spine/Bone.c -I$spine_root/include -o obj/Bone.o
clang -c $spine_root/src/spine/BoneData.c -I$spine_root/include -o obj/BoneData.o
clang -c $spine_root/src/spine/BoundingBoxAttachment.c -I$spine_root/include -o obj/BoundingBoxAttachment.o
clang -c $spine_root/src/spine/ClippingAttachment.c -I$spine_root/include -o obj/ClippingAttachment.o
clang -c $spine_root/src/spine/Color.c -I$spine_root/include -o obj/Color.o
clang -c $spine_root/src/spine/Event.c -I$spine_root/include -o obj/Event.o
clang -c $spine_root/src/spine/EventData.c -I$spine_root/include -o obj/EventData.o
clang -c $spine_root/src/spine/extension.c -I$spine_root/include -o obj/extension.o
clang -c $spine_root/src/spine/IkConstraint.c -I$spine_root/include -o obj/IkConstraint.o
clang -c $spine_root/src/spine/IkConstraintData.c -I$spine_root/include -o obj/IkConstraintData.o
clang -c $spine_root/src/spine/Json.c -I$spine_root/include -o obj/Json.o
clang -c $spine_root/src/spine/MeshAttachment.c -I$spine_root/include -o obj/MeshAttachment.o
clang -c $spine_root/src/spine/PathAttachment.c -I$spine_root/include -o obj/PathAttachment.o
clang -c $spine_root/src/spine/PathConstraint.c -I$spine_root/include -o obj/PathConstraint.o
clang -c $spine_root/src/spine/PathConstraintData.c -I$spine_root/include -o obj/PathConstraintData.o
clang -c $spine_root/src/spine/PointAttachment.c -I$spine_root/include -o obj/PointAttachment.o
clang -c $spine_root/src/spine/RegionAttachment.c -I$spine_root/include -o obj/RegionAttachment.o
clang -c $spine_root/src/spine/Skeleton.c -I$spine_root/include -o obj/Skeleton.o
clang -c $spine_root/src/spine/SkeletonBinary.c -I$spine_root/include -o obj/SkeletonBinary.o
clang -c $spine_root/src/spine/SkeletonBounds.c -I$spine_root/include -o obj/SkeletonBounds.o
clang -c $spine_root/src/spine/SkeletonClipping.c -I$spine_root/include -o obj/SkeletonClipping.o
clang -c $spine_root/src/spine/SkeletonData.c -I$spine_root/include -o obj/SkeletonData.o
clang -c $spine_root/src/spine/SkeletonJson.c -I$spine_root/include -o obj/SkeletonJson.o
clang -c $spine_root/src/spine/Skin.c -I$spine_root/include -o obj/Skin.o
clang -c $spine_root/src/spine/Slot.c -I$spine_root/include -o obj/Slot.o
clang -c $spine_root/src/spine/SlotData.c -I$spine_root/include -o obj/SlotData.o
clang -c $spine_root/src/spine/TransformConstraint.c -I$spine_root/include -o obj/TransformConstraint.o
clang -c $spine_root/src/spine/TransformConstraintData.c -I$spine_root/include -o obj/TransformConstraintData.o
clang -c $spine_root/src/spine/Triangulator.c -I$spine_root/include -o obj/Triangulator.o
clang -c $spine_root/src/spine/VertexAttachment.c -I$spine_root/include -o obj/VertexAttachment.o

ar rc obj/libspine.a obj/VertexEffect.o obj/Animation.o obj/AnimationState.o obj/AnimationStateData.o obj/Array.o obj/Atlas.o obj/AtlasAttachmentLoader.o obj/Attachment.o obj/AttachmentLoader.o obj/Bone.o obj/BoneData.o obj/BoundingBoxAttachment.o obj/ClippingAttachment.o obj/Color.o obj/Event.o obj/EventData.o obj/extension.o obj/IkConstraint.o obj/IkConstraintData.o obj/Json.o obj/MeshAttachment.o obj/PathAttachment.o obj/PathConstraint.o obj/PathConstraintData.o obj/PointAttachment.o obj/RegionAttachment.o obj/Skeleton.o obj/SkeletonBinary.o obj/SkeletonBounds.o obj/SkeletonClipping.o obj/SkeletonData.o obj/SkeletonJson.o obj/Skin.o obj/Slot.o obj/SlotData.o obj/TransformConstraint.o obj/TransformConstraintData.o obj/Triangulator.o obj/VertexAttachment.o
