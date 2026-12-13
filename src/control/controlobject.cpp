#include "control/controlobject.h"

#include <QCoreApplication>
#include <QDebug>
#include <QHash>
#include <QMutex>
#include <QMutexLocker>
#include <QThread>
#include <algorithm>

#include "moc_controlobject.cpp"

namespace {

struct Registry {
    QMutex mutex;
    QHash<QString, ControlObject*> controls;
};

Registry& registry() {
    static Registry instance;
    return instance;
}

QString registryKey(const ConfigKey& key) {
    return key.group + QLatin1Char('\n') + key.item;
}

// The thread that made the first control: the main thread
std::atomic<QThread*> s_pMainThread{nullptr};

} // namespace

ControlObject::ControlObject(const ConfigKey& key, QObject* pParent)
        : QObject(pParent),
          m_key(key),
          m_value(0.0),
          m_dirty(false),
          m_default(0.0),
          m_hasRange(false),
          m_minimum(0.0),
          m_maximum(0.0) {
    QThread* pExpected = nullptr;
    s_pMainThread.compare_exchange_strong(pExpected, QThread::currentThread());
    Registry& r = registry();
    QMutexLocker lock(&r.mutex);
    r.controls.insert(registryKey(key), this);
}

ControlObject::~ControlObject() {
    Registry& r = registry();
    QMutexLocker lock(&r.mutex);
    const QString name = registryKey(m_key);
    if (r.controls.value(name) == this) {
        r.controls.remove(name);
    }
}

void ControlObject::set(double value) {
    if (m_hasRange) {
        value = std::clamp(value, m_minimum, m_maximum);
    }
    const double previous = m_value.exchange(value, std::memory_order_relaxed);
    if (previous == value) {
        return;
    }
    if (QThread::currentThread() == s_pMainThread.load(std::memory_order_relaxed)) {
        emit valueChanged(value);
    } else {
        m_dirty.store(true, std::memory_order_release);
    }
}

ControlObject* ControlObject::getControl(const ConfigKey& key) {
    Registry& r = registry();
    QMutexLocker lock(&r.mutex);
    return r.controls.value(registryKey(key), nullptr);
}

ControlObject* ControlObject::getOrCreate(const ConfigKey& key) {
    if (ControlObject* pControl = getControl(key)) {
        return pControl;
    }
#ifndef QT_NO_DEBUG
    // The engine makes every control before the interface asks for one, so a
    // key that is not there is almost always a typo in the QML (the control
    // would exist, but nothing would ever move it)
    qWarning() << "ControlObject: the engine has no control" << key.group << key.item
               << "- an empty one is created";
#endif
    // Owned by the application, so it lives as long as the interface
    return new ControlObject(key, QCoreApplication::instance());
}

void ControlObject::flushPending() {
    // Copied, because a slot may create or remove controls
    QList<ControlObject*> controls;
    {
        Registry& r = registry();
        QMutexLocker lock(&r.mutex);
        controls = r.controls.values();
    }
    for (ControlObject* pControl : std::as_const(controls)) {
        if (pControl->m_dirty.exchange(false, std::memory_order_acquire)) {
            emit pControl->valueChanged(pControl->get());
        }
    }
}
