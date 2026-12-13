#pragma once

// A small stand-in for Mixxx's control system, with the API that the FX
// Station and the Groove Station use (get, set, valueChanged, ranges and
// button modes), so that their code stays as it was in Mixxx.
//
// A control is a double that any thread can read and write without locks.
// A change made on the main thread emits valueChanged() at once; a change
// made on another thread (the audio thread) is flagged, and the main thread
// emits it from flushPending(), which main.cpp calls every few milliseconds.

#include <QObject>
#include <QString>
#include <atomic>

struct ConfigKey {
    QString group;
    QString item;

    ConfigKey() = default;
    ConfigKey(const QString& group, const QString& item)
            : group(group),
              item(item) {
    }
};

class ControlObject : public QObject {
    Q_OBJECT
  public:
    explicit ControlObject(const ConfigKey& key, QObject* pParent = nullptr);
    ~ControlObject() override;

    double get() const {
        return m_value.load(std::memory_order_relaxed);
    }
    /// Safe to call from any thread, and from the audio thread: no locks and
    /// no allocations
    void set(double value);

    void setDefaultValue(double value) {
        m_default = value;
    }
    double defaultValue() const {
        return m_default;
    }
    const ConfigKey& getKey() const {
        return m_key;
    }

    /// The control of a key, or nullptr. Main thread only.
    static ControlObject* getControl(const ConfigKey& key);
    /// The control of a key, created (with no range) when the engine has none
    /// by that name: the interface may ask for a key before the engine makes
    /// it. Main thread only.
    static ControlObject* getOrCreate(const ConfigKey& key);
    /// Emits valueChanged() for the controls that another thread changed.
    /// Main thread only.
    static void flushPending();

  signals:
    void valueChanged(double value);

  protected:
    /// Values are kept inside this range (like a ControlPotmeter of Mixxx)
    void setRange(double minimum, double maximum) {
        m_hasRange = true;
        m_minimum = minimum;
        m_maximum = maximum;
    }

  private:
    const ConfigKey m_key;
    std::atomic<double> m_value;
    std::atomic<bool> m_dirty;
    double m_default;
    bool m_hasRange;
    double m_minimum;
    double m_maximum;
};
