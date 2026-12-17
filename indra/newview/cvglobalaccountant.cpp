/**
 * @file cvglobalaccountant.cpp
 * @brief Global Accountant: reading the money logs (see cvglobalaccountant.h).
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

#include "cvglobalaccountant.h"

#include "lldate.h"
#include "llstring.h"

#include <algorithm>
#include <cstdlib>

namespace
{
    // The viewer's own folders that look like account folders (one underscore)
    bool isViewerFolder(const std::string& name)
    {
        return name == "user_settings" || name == "browser_profile";
    }

    bool isSpace(char c)
    {
        return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
    }

    // A whole signed integer ("+250", "-100", "1250"); false for anything else
    bool parseInteger(const std::string& text, S64& value)
    {
        if (text.empty())
        {
            return false;
        }
        char* end = nullptr;
        const long long parsed = std::strtoll(text.c_str(), &end, 10);
        if (end == text.c_str())
        {
            return false;
        }
        value = parsed;
        return true;
    }

    std::vector<std::string> splitTabs(const std::string& line)
    {
        std::vector<std::string> fields;
        std::string::size_type start = 0;
        while (true)
        {
            const std::string::size_type tab = line.find('\t', start);
            fields.push_back(line.substr(start, tab == std::string::npos ? std::string::npos : tab - start));
            if (tab == std::string::npos)
            {
                return fields;
            }
            start = tab + 1;
        }
    }

    // Case-insensitive name order, as the app's localeCompare
    bool nameBefore(const std::string& a, const std::string& b)
    {
        return LLStringUtil::compareDict(a, b) < 0;
    }
}

bool CVGlobalAccountant::isAccountFolder(const std::string& name)
{
    if (isViewerFolder(name))
    {
        return false;
    }
    // first_last, optionally .grid: one underscore before any dot, no spaces, nothing empty
    const std::string::size_type dot = name.find('.');
    const std::string account = dot == std::string::npos ? name : name.substr(0, dot);
    if (dot != std::string::npos && dot + 1 >= name.size())
    {
        return false;
    }
    if (std::count(account.begin(), account.end(), '_') != 1 || std::any_of(account.begin(), account.end(), isSpace))
    {
        return false;
    }
    const std::string::size_type underscore = account.find('_');
    return underscore > 0 && underscore + 1 < account.size();
}

std::string CVGlobalAccountant::displayName(const std::string& folder)
{
    const std::string::size_type dot = folder.find('.');
    if (dot == std::string::npos)
    {
        std::string name = folder;
        const std::string resident = "_resident";
        if (name.size() > resident.size() && name.ends_with(resident))
        {
            name.resize(name.size() - resident.size());
        }
        std::replace(name.begin(), name.end(), '_', '.');
        return name;
    }
    std::string words = folder.substr(0, dot);
    bool word_start = true;
    for (char& c : words)
    {
        if (c == '_')
        {
            c = ' ';
            word_start = true;
        }
        else if (word_start)
        {
            c = (char)toupper((unsigned char)c);
            word_start = false;
        }
    }
    std::string grid = folder.substr(dot + 1);
    std::replace(grid.begin(), grid.end(), '_', ' ');
    return words + " (" + grid + ")";
}

CVGlobalAccountant::Log CVGlobalAccountant::parseLog(const std::string& text)
{
    Log log;
    std::string::size_type start = 0;
    while (start < text.size())
    {
        std::string::size_type end = text.find('\n', start);
        std::string line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
        start = end == std::string::npos ? text.size() : end + 1;
        if (!line.empty() && line.back() == '\r')
        {
            line.pop_back();
        }
        if (line.starts_with("#"))
        {
            // The header names the grid's currency (OpenSim grids may use another symbol)
            const std::string before = "# Every change of the ";
            const std::string after = " balance";
            const std::string::size_type end_of_currency = line.find(after, before.size());
            if (line.starts_with(before) && end_of_currency != std::string::npos && end_of_currency > before.size())
            {
                log.currency = line.substr(before.size(), end_of_currency - before.size());
            }
            continue;
        }
        const std::vector<std::string> fields = splitTabs(line);
        if (fields.size() < 3)
        {
            continue;
        }
        Entry entry;
        LLDate date;
        if (!date.fromString(fields[0]) || !parseInteger(fields[1], entry.change) || !parseInteger(fields[2], entry.balance))
        {
            continue;
        }
        entry.time = date.secondsSinceEpoch();
        entry.name = fields.size() > 3 ? fields[3] : "";
        entry.object = fields.size() > 4 ? fields[4] : "";
        entry.kind = fields.size() > 5 ? fields[5] : "";
        entry.key = fields.size() > 6 ? fields[6] : "";
        log.entries.push_back(entry);
    }
    return log;
}

CVGlobalAccountant::Row CVGlobalAccountant::summarize(const std::string& folder, const Log& log)
{
    Row row;
    row.folder = folder;
    row.name = displayName(folder);
    row.currency = log.currency;
    if (!log.entries.empty())
    {
        row.has_balance = true;
        row.balance = log.entries.back().balance;
        row.as_of = log.entries.back().time;
    }
    return row;
}

bool CVGlobalAccountant::rowBefore(const Row& a, const Row& b)
{
    if (a.has_balance != b.has_balance)
    {
        return a.has_balance;
    }
    if (a.has_balance && a.balance != b.balance)
    {
        return a.balance > b.balance;
    }
    return nameBefore(a.name, b.name);
}

void CVGlobalAccountant::splitLedger(const Log& log, std::vector<Entry>& income, std::vector<Entry>& expenses)
{
    income.clear();
    expenses.clear();
    for (auto it = log.entries.rbegin(); it != log.entries.rend(); ++it)
    {
        if (it->change > 0)
        {
            income.push_back(*it);
        }
        else if (it->change < 0)
        {
            expenses.push_back(*it);
        }
    }
}

std::vector<CVGlobalAccountant::Group> CVGlobalAccountant::groupByCounterparty(const std::vector<Entry>& newest_first)
{
    std::vector<Group> groups;
    std::map<std::string, size_t> index;
    for (const Entry& entry : newest_first)
    {
        const std::string label = !entry.name.empty() ? entry.name : !entry.object.empty() ? entry.object : entry.kind;
        const std::string id = !entry.key.empty() ? entry.key : "name:" + label;
        auto found = index.find(id);
        if (found == index.end())
        {
            Group group;
            group.id = id;
            group.name = label.empty() ? "-" : label;
            group.last = entry.time;
            found = index.emplace(id, groups.size()).first;
            groups.push_back(group);
        }
        Group& group = groups[found->second];
        group.total += entry.change;
        group.count += 1;
        group.entries.push_back(entry);
    }
    std::stable_sort(groups.begin(), groups.end(), [](const Group& a, const Group& b)
    {
        const S64 size_a = llabs(a.total);
        const S64 size_b = llabs(b.total);
        if (size_a != size_b)
        {
            return size_a > size_b;
        }
        return nameBefore(a.name, b.name);
    });
    return groups;
}

std::map<std::string, CVGlobalAccountant::Known> CVGlobalAccountant::parseNameCache(const LLSD& cache)
{
    std::map<std::string, Known> names;
    const LLSD& agents = cache["agents"];
    for (LLSD::map_const_iterator it = agents.beginMap(); it != agents.endMap(); ++it)
    {
        const std::string username = it->second["username"].asString();
        LLUUID id;
        if (username.empty() || !id.set(it->first, false))
        {
            continue;
        }
        names[username] = Known{ id, it->second["display_name"].asString() };
    }
    return names;
}

std::string CVGlobalAccountant::slUsername(const std::string& folder)
{
    return folder.find('.') == std::string::npos ? displayName(folder) : std::string();
}

std::string CVGlobalAccountant::fullName(const std::string& username, const std::string& display_name)
{
    std::string spaced = username;
    std::replace(spaced.begin(), spaced.end(), '.', ' ');
    std::string lower = display_name;
    LLStringUtil::toLower(lower);
    if (display_name.empty() || lower == spaced)
    {
        return username;
    }
    return display_name + " (" + username + ")";
}

LLUUID CVGlobalAccountant::profileImageId(const std::string& html)
{
    const std::string marker = "<meta name=\"imageid\" content=\"";
    const std::string::size_type at = html.find(marker);
    if (at == std::string::npos)
    {
        return LLUUID::null;
    }
    const std::string text = html.substr(at + marker.size(), 36);
    LLUUID id;
    if (text.size() != 36 || html.compare(at + marker.size() + 36, 1, "\"") != 0 || !id.set(text, false))
    {
        return LLUUID::null;
    }
    return id;
}

std::string CVGlobalAccountant::amountText(const std::string& currency, bool has_amount, S64 amount)
{
    if (!has_amount)
    {
        return currency + "-";
    }
    std::string digits = std::to_string(amount < 0 ? -amount : amount);
    for (S32 at = (S32)digits.size() - 3; at > 0; at -= 3)
    {
        digits.insert(at, ",");
    }
    return (amount < 0 ? "-" : "") + currency + digits;
}
