#pragma once

#include "control/controlobject.h"

/// A knob or slider with a range
class ControlPotmeter : public ControlObject {
  public:
    ControlPotmeter(const ConfigKey& key,
            double minimum,
            double maximum,
            QObject* pParent = nullptr)
            : ControlObject(key, pParent) {
        setRange(minimum, maximum);
    }
};
