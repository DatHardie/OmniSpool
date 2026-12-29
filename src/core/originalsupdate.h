#ifndef ORIGINALSUPDATE_H
#define ORIGINALSUPDATE_H

#include "webupdate.h"

#include <QMap>

// Files of the original projects, for displays
class OriginalsUpdate : public WebUpdate
{
    Q_OBJECT

public:
    explicit OriginalsUpdate(QObject *parent = nullptr);

    // have: full dates of the display
    // Only what is newer is loaded
    void start(const QMap<Kind, QString> &have);

    struct File
    {
        QString name; // on the card
        QString path;
        qint64 size = 0;
    };
    struct Files
    {
        QString date; // full; empty: not all there
        QList<File> files; // the index comes last
    };
    static Files files(Kind kind);

protected:
    QString partName(Kind kind) const override;
    std::unique_ptr<Loader> newLoader(Kind kind, QString *error) override;
    QString ended(Kind, const Loader &) override { return {}; }

private:
    QMap<Kind, QString> m_have;
};

#endif // ORIGINALSUPDATE_H
