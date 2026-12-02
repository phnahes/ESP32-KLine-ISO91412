#pragma once

#include <cstdint>
#include <mutex>
#include <vector>

#include "Dtc.h"

// Thread-safe store for stored / pending / permanent DTCs.
class DtcStore {
public:
    void set(uint8_t mode, const std::vector<Dtc>& list);
    void snapshot(std::vector<Dtc>& stored,
                  std::vector<Dtc>& pending,
                  std::vector<Dtc>& permanent) const;
    uint32_t version() const;
    size_t count() const;

private:
    mutable std::mutex _mutex;
    std::vector<Dtc> _stored;
    std::vector<Dtc> _pending;
    std::vector<Dtc> _permanent;
    uint32_t _version = 0;
};
