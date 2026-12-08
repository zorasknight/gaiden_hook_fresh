#include "APActiveState.h"

#include <fstream>
#include <filesystem>
#include <stdio.h>
#include <nlohmann/json.hpp>
#include "Console.h"
#include "APOptions.h"

using json = nlohmann::json;


bool APActiveState::Load()
{
    std::filesystem::path statePath(filename);

    if (!statePath.parent_path().empty())
    {
        std::filesystem::create_directories(
            statePath.parent_path()
        );
    }

    bool changed = false;

    {
        std::lock_guard<std::mutex> lock(itemsMutex);

    items.clear();

    std::ifstream file(filename);

    if (!file.good())
    {
        printf(
            "/r[AP] timeline_state.json not found\n"
        );

        return false;
    }

    try
    {
        json data;

        file >> data;

        if (!data.is_array())
        {
            printf(
                "/r[AP] timeline_state.json must contain a JSON array\n"
            );

            return false;
        }

        for (const auto& value : data)
        {
            TimelineMapping mapping;

            mapping.name =
                value.value("name", "");

            mapping.timeline_primary =
                value.value("timeline_primary", 0u);

            mapping.timeline_secondary =
                value.value("timeline_secondary", 0u);

            mapping.timeline_clock =
                value.value("timeline_clock", 0u);

            mapping.value =
                value.value("value", 0u);

            mapping.item_key =
                value.value("item_key", int64_t(0));

            mapping.lock_state =
                value.value("lock_state", 0u);

            mapping.lock = value.value(
                "lock",
                std::vector<uint32_t>{}
            );

            mapping.unlock = value.value(
                "unlock",
                std::vector<uint32_t>{}
            );

            if (mapping.item_key == 0)
                continue;

            //ability key setting.
            if (!g_APOptions.GetAbilityKey())
            {
                if (
                    mapping.item_key == 6315 ||
                    mapping.item_key == 6316 ||
                    mapping.item_key == 6317 ||
                    mapping.item_key == 6318
                    )
                {
                    if (mapping.lock_state != 1 || !mapping.unlock.empty())
                    {
                        mapping.lock_state = 1;
                        mapping.unlock.clear();
                        changed = true;
                    }
                }
            }

            //grapple key setting.
            if (!g_APOptions.GetGrappleKey())
            {
                if (mapping.item_key == 6319)
                {
                    if (mapping.lock_state != 1 || !mapping.unlock.empty())
                    {
                        mapping.lock_state = 1;
                        mapping.unlock.clear();
                        changed = true;
                    }
                }
            }

            items[mapping.item_key] = std::move(mapping);
        }
    }
    catch (const std::exception& e)
    {
        printf(
            "/r[AP] Failed to load timeline_state.json: %s\n",
            e.what()
        );

        items.clear();

        return false;
    }
    }

    if (changed)
    {
        Save();
    }

    printf(
        "/g[AP] Loaded %zu timeline mappings\n",
        items.size()
    );

    return true;
}


bool APActiveState::GetByItemKey(
    int64_t itemKey,
    TimelineMapping& mapping
) const
{
    std::lock_guard<std::mutex> lock(itemsMutex);

    auto it = items.find(itemKey);

    if (it == items.end())
        return false;

    mapping = it->second;

    return true;
}


bool APActiveState::SetValue(
    int64_t itemKey,
    uint32_t value
)
{
    std::lock_guard<std::mutex> lock(itemsMutex);

    auto it = items.find(itemKey);

    if (it == items.end())
        return false;

    it->second.value = value;

    return true;
}

std::vector<TimelineMapping> APActiveState::GetAllMappings() const
{
    std::lock_guard<std::mutex> lock(itemsMutex);

    std::vector<TimelineMapping> mappings;
    mappings.reserve(items.size());

    for (const auto& [itemKey, mapping] : items)
    {
        mappings.push_back(mapping);
    }

    return mappings;
}

std::vector<TimelineMapping> APActiveState::ProcessLockEvent(
    uint32_t primary,
    uint32_t secondary,
    uint32_t clock
)
{
    bool changed = false;

    std::vector<TimelineMapping> lockedMappings;

    {
        std::lock_guard<std::mutex> lock(itemsMutex);

        for (auto& [itemKey, mapping] : items)
        {
            if (
                mapping.lock.size() == 3 &&
                mapping.lock[0] == primary &&
                mapping.lock[1] == secondary &&
                mapping.lock[2] == clock
                )
            {
                if (mapping.lock_state != 1)
                {
                    mapping.lock_state = 1;
                    changed = true;

                    lockedMappings.push_back(mapping);

                    printf(
                        "[Timeline] Locked: %s\n",
                        mapping.name.c_str()
                    );
                }
            }

            if (
                mapping.unlock.size() == 3 &&
                mapping.unlock[0] == primary &&
                mapping.unlock[1] == secondary &&
                mapping.unlock[2] == clock
                )
            {
                if (mapping.lock_state != 0)
                {
                    mapping.lock_state = 0;
                    changed = true;

                    printf(
                        "[Timeline] Unlocked: %s\n",
                        mapping.name.c_str()
                    );
                }
            }
        }
    }

    if (changed)
    {
        Save();
    }

    return lockedMappings;
}


bool APActiveState::Save() const
{
    std::lock_guard<std::mutex> lock(itemsMutex);

    try
    {
        json data = json::array();

        for (const auto& [itemKey, mapping] : items)
        {
            data.push_back({
                {"name", mapping.name},
                {"timeline_primary", mapping.timeline_primary},
                {"timeline_secondary", mapping.timeline_secondary},
                {"timeline_clock", mapping.timeline_clock},
                {"value", mapping.value},
                {"item_key", mapping.item_key},
                {"lock_state", mapping.lock_state},
                {"lock", mapping.lock},
                {"unlock", mapping.unlock}
                });
        }

        std::ofstream file(filename);

        if (!file.good())
            return false;

        file << data.dump(4);

        return file.good();
    }
    catch (const std::exception& e)
    {
        printf(
            "/r[AP] Failed to save timeline_state.json: %s\n",
            e.what()
        );

        return false;
    }
}


APActiveState g_APActiveStates;