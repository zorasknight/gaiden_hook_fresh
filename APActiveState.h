#pragma once

#include <string>
#include <unordered_map>
#include <cstdint>
#include <mutex>
#include <vector>

struct TimelineMapping
{
    std::string name;

    uint32_t timeline_primary = 0;
    uint32_t timeline_secondary = 0;
    uint32_t timeline_clock = 0;

    uint32_t value = 0;
    int64_t item_key = 0;

    uint32_t lock_state = 0;

    std::vector<uint32_t> lock;
    std::vector<uint32_t> unlock;
};

class APActiveState
{
public:
    bool Load();
    bool Save() const;
    std::vector<TimelineMapping> GetAllMappings() const;

    // Look up a mapping using its Archipelago item key.
    bool GetByItemKey(
        int64_t itemKey,
        TimelineMapping& mapping
    ) const;

    // Update the mapping's value.
    bool SetValue(
        int64_t itemKey,
        uint32_t value
    );

    std::vector<TimelineMapping> ProcessLockEvent(
        uint32_t primary,
        uint32_t secondary,
        uint32_t clock
    );

private:
    std::unordered_map<int64_t, TimelineMapping> items;

    mutable std::mutex itemsMutex;

    std::string filename =
        "mods/Gaiden_Rando/timeline_state.json";
};

extern APActiveState g_APActiveStates;