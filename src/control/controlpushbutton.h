#pragma once

#include "control/controlobject.h"

namespace mixxx {
namespace control {
enum class ButtonMode {
    PushButton,
    Toggle,
};
} // namespace control
} // namespace mixxx

/// A button. The interface writes its values directly (a toggle button holds
/// its state number), so the mode and the number of states are only kept for
/// reference.
class ControlPushButton : public ControlObject {
  public:
    explicit ControlPushButton(const ConfigKey& key,
            bool persist = false,
            double defaultValue = 0.0,
            QObject* pParent = nullptr)
            : ControlObject(key, pParent),
              m_mode(mixxx::control::ButtonMode::PushButton),
              m_states(2) {
        Q_UNUSED(persist);
        set(defaultValue);
        setDefaultValue(defaultValue);
    }

    void setButtonMode(mixxx::control::ButtonMode mode) {
        m_mode = mode;
    }
    void setStates(int states) {
        m_states = states;
    }
    int states() const {
        return m_states;
    }

  private:
    mixxx::control::ButtonMode m_mode;
    int m_states;
};
