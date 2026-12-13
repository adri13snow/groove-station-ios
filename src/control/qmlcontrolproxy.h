#pragma once

#include <QObject>
#include <QPointer>
#include <QString>

class ControlObject;

/// The `Mixxx.ControlProxy` of the QML files: the control of a group and a key,
/// with a `value` that can be read, bound and written.
///
///   Mixxx.ControlProxy { id: play; group: "[GrooveStation]"; key: "play" }
///   ... play.value ...
class QmlControlProxy : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString group READ group WRITE setGroup NOTIFY groupChanged)
    Q_PROPERTY(QString key READ key WRITE setKey NOTIFY keyChanged)
    Q_PROPERTY(double value READ value WRITE setValue NOTIFY valueChanged)
    // Accepted, as in Mixxx, but not needed here: changes reach the
    // interface every 16 ms in any case
    Q_PROPERTY(int updateInterval READ updateInterval WRITE setUpdateInterval NOTIFY updateIntervalChanged)
  public:
    explicit QmlControlProxy(QObject* pParent = nullptr);

    QString group() const {
        return m_group;
    }
    void setGroup(const QString& group);
    QString key() const {
        return m_key;
    }
    void setKey(const QString& key);

    double value() const;
    void setValue(double value);

    int updateInterval() const {
        return m_updateInterval;
    }
    void setUpdateInterval(int interval);

  signals:
    void groupChanged();
    void keyChanged();
    void valueChanged();
    void updateIntervalChanged();

  private:
    void bind();

    QString m_group;
    QString m_key;
    QPointer<ControlObject> m_pControl;
    int m_updateInterval = 0;
};
