#include "DtcStore.h"

void DtcStore::set(uint8_t mode, const std::vector<Dtc>& list) {
    std::lock_guard<std::mutex> lock(_mutex);
    switch (mode) {
        case 0x03:
            _stored = list;
            break;
        case 0x07:
            _pending = list;
            break;
        case 0x0A:
            _permanent = list;
            break;
        default:
            return;
    }
    ++_version;
}

void DtcStore::snapshot(std::vector<Dtc>& stored,
                        std::vector<Dtc>& pending,
                        std::vector<Dtc>& permanent) const {
    std::lock_guard<std::mutex> lock(_mutex);
    stored = _stored;
    pending = _pending;
    permanent = _permanent;
}

uint32_t DtcStore::version() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return _version;
}

size_t DtcStore::count() const {
    std::lock_guard<std::mutex> lock(_mutex);
    return _stored.size() + _pending.size() + _permanent.size();
}
