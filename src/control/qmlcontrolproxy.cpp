#include "control/qmlcontrolproxy.h"

#include "control/controlobject.h"
#include "moc_qmlcontrolproxy.cpp"

QmlControlProxy::QmlControlProxy(QObject* pParent)
        : QObject(pParent) {
}

void QmlControlProxy::setGroup(const QString& group) {
    if (group == m_group) {
        return;
    }
    m_group = group;
    emit groupChanged();
    bind();
}

void QmlControlProxy::setKey(const QString& key) {
    if (key == m_key) {
        return;
    }
    m_key = key;
    emit keyChanged();
    bind();
}

double QmlControlProxy::value() const {
    return m_pControl ? m_pControl->get() : 0.0;
}

void QmlControlProxy::setValue(double value) {
    if (m_pControl) {
        // Emits valueChanged() of the control at once, which comes back here
        m_pControl->set(value);
    }
}

void QmlControlProxy::setUpdateInterval(int interval) {
    if (interval == m_updateInterval) {
        return;
    }
    m_updateInterval = interval;
    emit updateIntervalChanged();
}

void QmlControlProxy::bind() {
    if (m_pControl) {
        disconnect(m_pControl, nullptr, this, nullptr);
        m_pControl = nullptr;
    }
    if (!m_group.isEmpty() && !m_key.isEmpty()) {
        m_pControl = ControlObject::getOrCreate(ConfigKey(m_group, m_key));
        connect(m_pControl, &ControlObject::valueChanged, this, &QmlControlProxy::valueChanged);
    }
    // The value is that of another control now
    emit valueChanged();
}
