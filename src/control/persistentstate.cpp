#include "control/persistentstate.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <cmath>

#include "moc_persistentstate.cpp"

namespace {
constexpr int kFileVersion = 1;
// A change is written this long after the last one, so a knob that is being
// turned does not write the file on every movement
constexpr int kSaveDelayMillis = 1500;
} // namespace

PersistentState::PersistentState(QObject* pParent)
        : QObject(pParent) {
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(kSaveDelayMillis);
    connect(&m_saveTimer, &QTimer::timeout, this, &PersistentState::save);
}

PersistentState::~PersistentState() {
    save();
}

QString PersistentState::filePath() {
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) +
            QStringLiteral("/state.json");
}

QString PersistentState::entryName(const ConfigKey& key) {
    return key.group + QLatin1Char('/') + key.item;
}

void PersistentState::add(const QString& group, const QString& item) {
    const ConfigKey key(group, item);
    ControlObject* pControl = ControlObject::getControl(key);
    if (!pControl) {
        qWarning() << "PersistentState: there is no control" << entryName(key);
        return;
    }
    m_entries.append({key, pControl});
    connect(pControl, &ControlObject::valueChanged, this, [this] {
        if (!m_saveTimer.isActive()) {
            m_saveTimer.start();
        }
    });
}

void PersistentState::load() {
    QFile file(filePath());
    if (file.open(QIODevice::ReadOnly)) {
        const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
        const QJsonObject controls = doc.object().value(QStringLiteral("controls")).toObject();
        for (const Entry& entry : std::as_const(m_entries)) {
            const QJsonValue value = controls.value(entryName(entry.key));
            // A value that is not a finite number is left out: the control
            // keeps its default (the range of the control does the rest)
            if (entry.pControl && value.isDouble() && std::isfinite(value.toDouble())) {
                entry.pControl->set(value.toDouble());
            }
        }
    }
    // What the controls hold now is what is on disk: no write until a change
    m_saved = serialize();
    m_saveTimer.stop();
}

QByteArray PersistentState::serialize() const {
    QJsonObject controls;
    for (const Entry& entry : m_entries) {
        if (entry.pControl) {
            controls.insert(entryName(entry.key),
                    std::round(entry.pControl->get() * 10000.0) / 10000.0);
        }
    }
    const QJsonObject root{
            {QStringLiteral("version"), kFileVersion},
            {QStringLiteral("controls"), controls},
    };
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

void PersistentState::save() {
    m_saveTimer.stop();
    const QByteArray data = serialize();
    if (data == m_saved) {
        return;
    }
    QDir().mkpath(QFileInfo(filePath()).absolutePath());
    QSaveFile file(filePath());
    if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
        qWarning() << "PersistentState: unable to save" << filePath();
        return;
    }
    m_saved = data;
}
