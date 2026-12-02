#include "DtcDescriptions.h"

#include <cstring>

namespace {

struct Entry {
    const char* code;
    const char* text;
};

const Entry kEntries[] = {
    {"P0010", "Variable valve timing control solenoid circuit (bank 1)"},
    {"P0011", "Variable valve timing out of range (bank 1)"},
    {"P0101", "Mass air flow (MAF) sensor circuit range/performance"},
    {"P0102", "MAF sensor low input"},
    {"P0103", "MAF sensor high input"},
    {"P0106", "Manifold absolute pressure (MAP) sensor range/performance"},
    {"P0107", "MAP sensor low input"},
    {"P0108", "MAP sensor high input"},
    {"P0112", "Intake air temperature (IAT) sensor low input"},
    {"P0113", "Intake air temperature (IAT) sensor high input"},
    {"P0116", "Engine coolant temperature sensor range/performance"},
    {"P0117", "Engine coolant temperature sensor low input"},
    {"P0118", "Engine coolant temperature sensor high input"},
    {"P0121", "Throttle position sensor (TPS) range/performance"},
    {"P0122", "Throttle position sensor low input"},
    {"P0123", "Throttle position sensor high input"},
    {"P0125", "Excessive time to reach closed-loop coolant temperature"},
    {"P0130", "Oxygen sensor circuit (bank 1, sensor 1)"},
    {"P0131", "Oxygen sensor low voltage (bank 1, sensor 1)"},
    {"P0132", "Oxygen sensor high voltage (bank 1, sensor 1)"},
    {"P0133", "Oxygen sensor slow response (bank 1, sensor 1)"},
    {"P0134", "No activity from oxygen sensor (bank 1, sensor 1)"},
    {"P0135", "Oxygen sensor heater circuit (bank 1, sensor 1)"},
    {"P0141", "Oxygen sensor heater circuit (bank 1, sensor 2)"},
    {"P0171", "System too lean (bank 1)"},
    {"P0172", "System too rich (bank 1)"},
    {"P0300", "Random/multiple cylinder misfire detected"},
    {"P0301", "Cylinder 1 misfire detected"},
    {"P0302", "Cylinder 2 misfire detected"},
    {"P0303", "Cylinder 3 misfire detected"},
    {"P0304", "Cylinder 4 misfire detected"},
    {"P0325", "Knock sensor circuit malfunction"},
    {"P0335", "Crankshaft position sensor circuit malfunction"},
    {"P0340", "Camshaft position sensor circuit malfunction"},
    {"P0401", "Exhaust gas recirculation flow insufficient"},
    {"P0420", "Catalyst efficiency below threshold (bank 1)"},
    {"P0442", "Evaporative emission system small leak detected"},
    {"P0455", "Evaporative emission system large leak detected"},
    {"P0500", "Vehicle speed sensor malfunction"},
    {"P0505", "Idle control system malfunction"},
    {"P0506", "Idle speed lower than expected"},
    {"P0507", "Idle speed higher than expected"},
    {"P0700", "Transmission control system malfunction"},
    {"P1129", "Throttle/accelerator pedal position (Honda)"},
    {"P1362", "Camshaft position sensor signal (Honda)"},
    {"U0100", "Lost communication with engine control module"},
};

}  // namespace

const char* describeDtc(const char* code) {
    if (code == nullptr) {
        return "Invalid code";
    }
    for (const auto& entry : kEntries) {
        if (std::strcmp(entry.code, code) == 0) {
            return entry.text;
        }
    }
    return "Consult the service manual";
}
