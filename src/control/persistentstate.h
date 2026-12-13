#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>

#include "control/controlobject.h"

/// Keeps the value of some controls between runs: the tempo, the volumes,
/// the knobs of the synths and of the effects... (the patterns of the Groove
/// Station have a file of their own, see GrooveStation::saveNow()).
///
/// Main thread only. Usage: add() every control that must be kept, load()
/// once, before the interface is made, and save() when the app leaves the
/// screen. Changes are also written by themselves, a moment after the last
/// one, and only when something is different from what is on disk.
class PersistentState : public QObject {
    Q_OBJECT
  public:
    explicit PersistentState(QObject* pParent = nullptr);
    ~PersistentState() override;

    /// Keeps a control. A key that the engine does not make is skipped.
    void add(const QString& group, const QString& item);

    /// Sets the controls to what the file holds (the ones it lacks keep their
    /// default). Call it after every add().
    void load();

    /// Writes the file now, if the values changed
    void save();

  private:
    struct Entry {
        ConfigKey key;
        QPointer<ControlObject> pControl;
    };

    QByteArray serialize() const;
    static QString filePath();
    static QString entryName(const ConfigKey& key);

    QList<Entry> m_entries;
    QTimer m_saveTimer;
    QByteArray m_saved;
};
