/**
 * @file cvfriendnoticesheader.cpp
 * @brief Friends' log in and log out notices: the status in a V2 chat header.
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

#include "cvfriendnotices.h"

#include "llstyle.h"
#include "lltextbox.h"
#include "lluicolortable.h"

void CVFriendNotices::appendHeaderStatus(LLTextBox* name_box, const std::string& status, const LLStyle::Params& name_style)
{
    if (!name_box || status.empty())
    {
        return;
    }
    LLStyle::Params style;
    const LLUIColor color = LLUIColorTable::instance().getColor("ChatHistoryTextColor");
    style.color(color);
    style.readonly_color(color);
    style.font.name("SansSerifSmall");
    style.font.style(name_style.font.style);
    name_box->appendText(" " + status, false, style);
}
