/**
 * @file cvobjectsnapshot.cpp
 * @brief Packs an object's current state as a compressed object update, the format the object cache replays.
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026 Luna Witch
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "cvobjectsnapshot.h"

#include "lldatapacker.h"
#include "llnamevalue.h"
#include "lltextureanim.h"
#include "llviewerobject.h"
#include "llviewertextureanim.h"
#include "llvolumemessage.h"
#include "llvovolume.h"

namespace
{
    constexpr S32 MAX_SNAPSHOT_SIZE = 16384;
    constexpr S32 MAX_PARAM_SIZE = 1024; // MAX_OBJECT_PARAMS_SIZE in llviewerobject.cpp

    // the compressed update's flags (SpecialCode), as read in LLViewerObject::processUpdateMessage
    constexpr U32 FLAG_TEXT = 0x4;
    constexpr U32 FLAG_PARENT = 0x20;
    constexpr U32 FLAG_TEXTURE_ANIM = 0x40;
    constexpr U32 FLAG_ANGULAR_VELOCITY = 0x80;
    constexpr U32 FLAG_NAME_VALUES = 0x100;
}

// static
LLSD CVObjectSnapshot::pack(LLViewerObject* object)
{
    if (!object || object->isDead() || object->getPCode() != LL_PCODE_VOLUME || !object->getVolume())
    {
        return LLSD();
    }
    LLVOVolume* volume = (LLVOVolume*)object;

    std::string name_values;
    for (const auto& pair : object->mNameValuePairs)
    {
        if (!name_values.empty())
        {
            name_values += '\n';
        }
        name_values += pair.second->printNameValue();
    }

    U32 flags = 0;
    const LLViewerObject* parent = (const LLViewerObject*)object->getParent();
    if (parent && !parent->isAvatar())
    {
        flags |= FLAG_PARENT;
    }
    if (!object->mHudText.empty())
    {
        flags |= FLAG_TEXT;
    }
    if (volume->mTextureAnimp)
    {
        flags |= FLAG_TEXTURE_ANIM;
    }
    if (!object->getAngularVelocity().isExactlyZero())
    {
        flags |= FLAG_ANGULAR_VELOCITY;
    }
    if (!name_values.empty())
    {
        flags |= FLAG_NAME_VALUES;
    }

    std::vector<U8> buffer(MAX_SNAPSHOT_SIZE);
    LLDataPackerBinaryBuffer dp(buffer.data(), MAX_SNAPSHOT_SIZE);
    bool ok = true;
    ok &= dp.packUUID(object->getID(), "ID");
    ok &= dp.packU32(object->getLocalID(), "LocalID");
    ok &= dp.packU8(object->getPCode(), "PCode");
    ok &= dp.packU8(object->getAttachmentState(), "State");
    ok &= dp.packU32(object->getCRC(), "CRC");
    ok &= dp.packU8(object->getMaterial(), "Material");
    ok &= dp.packU8(object->getClickAction(), "ClickAction");
    ok &= dp.packVector3(object->getScale(), "Scale");
    ok &= dp.packVector3(object->getPosition(), "Pos");
    ok &= dp.packVector3(object->getRotation().packToVector3(), "Rot");
    ok &= dp.packU32(flags, "SpecialCode");
    ok &= dp.packUUID(object->mOwnerID, "Owner");
    if (flags & FLAG_ANGULAR_VELOCITY)
    {
        ok &= dp.packVector3(object->getAngularVelocity(), "Omega");
    }
    if (flags & FLAG_PARENT)
    {
        ok &= dp.packU32(parent->getLocalID(), "ParentID");
    }
    if (flags & FLAG_TEXT)
    {
        LLColor4U color;
        color.setVecScaleClamp(object->mHudTextColor);
        color.mV[3] = 255 - color.mV[3]; // the reader turns it back
        ok &= dp.packString(object->mHudText, "Text");
        ok &= dp.packBinaryDataFixed(color.mV, 4, "Color");
    }

    std::vector<std::pair<U16, std::vector<U8>>> params;
    for (size_t i = 0; i < object->mExtraParameterList.size(); ++i)
    {
        const auto& entry = object->mExtraParameterList[i];
        if (entry.in_use && *entry.in_use && entry.data)
        {
            U8 param_buffer[MAX_PARAM_SIZE];
            LLDataPackerBinaryBuffer param_dp(param_buffer, MAX_PARAM_SIZE);
            if (entry.data->pack(param_dp))
            {
                params.emplace_back((U16)((i + 1) << 4),
                                    std::vector<U8>(param_buffer, param_buffer + param_dp.getCurrentSize()));
            }
        }
    }
    ok &= dp.packU8((U8)params.size(), "num_params");
    for (const auto& param : params)
    {
        ok &= dp.packU16(param.first, "param_type");
        ok &= dp.packBinaryData(param.second.data(), (S32)param.second.size(), "param_data");
    }

    if (flags & FLAG_NAME_VALUES)
    {
        ok &= dp.packString(name_values, "NV");
    }

    ok &= LLVolumeMessage::packVolumeParams(&object->getVolume()->getParams(), dp);
    ok &= object->packTEMessage(dp);
    if (flags & FLAG_TEXTURE_ANIM)
    {
        volume->mTextureAnimp->packTAMessage(dp);
    }

    if (!ok || dp.getCurrentSize() <= 0)
    {
        return LLSD();
    }
    buffer.resize(dp.getCurrentSize());
    return LLSD(buffer);
}

// static
bool CVObjectSnapshot::verify(const LLSD::Binary& data)
{
    if (data.empty())
    {
        return false;
    }
    LLDataPackerBinaryBuffer dp(const_cast<U8*>(data.data()), (S32)data.size());
    LLUUID id, owner;
    U32 local_id = 0, crc = 0, flags = 0, parent_id = 0;
    U8 pcode = 0, state = 0, material = 0, click_action = 0;
    LLVector3 scale, pos, rot, omega;
    bool ok = true;
    ok &= dp.unpackUUID(id, "ID");
    ok &= dp.unpackU32(local_id, "LocalID");
    ok &= dp.unpackU8(pcode, "PCode");
    ok &= dp.unpackU8(state, "State");
    ok &= dp.unpackU32(crc, "CRC");
    ok &= dp.unpackU8(material, "Material");
    ok &= dp.unpackU8(click_action, "ClickAction");
    ok &= dp.unpackVector3(scale, "Scale");
    ok &= dp.unpackVector3(pos, "Pos");
    ok &= dp.unpackVector3(rot, "Rot");
    ok &= dp.unpackU32(flags, "SpecialCode");
    ok &= dp.unpackUUID(owner, "Owner");
    if (flags & FLAG_ANGULAR_VELOCITY)
    {
        ok &= dp.unpackVector3(omega, "Omega");
    }
    if (flags & FLAG_PARENT)
    {
        ok &= dp.unpackU32(parent_id, "ParentID");
    }
    if (flags & FLAG_TEXT)
    {
        std::string text;
        U8 color[4];
        ok &= dp.unpackString(text, "Text");
        ok &= dp.unpackBinaryDataFixed(color, 4, "Color");
    }
    U8 num_params = 0;
    ok &= dp.unpackU8(num_params, "num_params");
    for (U8 i = 0; ok && i < num_params; ++i)
    {
        U16 type = 0;
        U8 param_buffer[MAX_PARAM_SIZE];
        S32 size = 0;
        ok &= dp.unpackU16(type, "param_type");
        ok &= dp.unpackBinaryData(param_buffer, MAX_PARAM_SIZE, size, "param_data");
    }
    if (flags & FLAG_NAME_VALUES)
    {
        std::string name_values;
        ok &= dp.unpackString(name_values, "NV");
    }
    LLVolumeParams volume_params;
    ok &= LLVolumeMessage::unpackVolumeParams(&volume_params, dp);
    U8 texture_entries[4096]; // MAX_TE_BUFFER in LLPrimitive::unpackTEMessage
    S32 texture_entries_size = 0;
    ok &= dp.unpackBinaryData(texture_entries, sizeof(texture_entries), texture_entries_size, "TextureEntry");
    if (flags & FLAG_TEXTURE_ANIM)
    {
        LLTextureAnim anim;
        anim.unpackTAMessage(dp);
    }
    return ok && dp.getCurrentSize() == (S32)data.size();
}
