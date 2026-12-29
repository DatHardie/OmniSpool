#ifndef DATABASEUPDATE_H
#define DATABASEUPDATE_H

#include "webupdate.h"

class Databases;

// Newer databases of the program from the web
class DatabaseUpdate : public WebUpdate
{
    Q_OBJECT

public:
    using Origin = osc::database::Origin;

    explicit DatabaseUpdate(Databases *databases, QObject *parent = nullptr);

    // Tests: this server in place of the origin's
    void setSource(const QString &baseUrl, int timeoutMs, Origin origin = Origin::Branch);

protected:
    std::unique_ptr<Loader> newLoader(Kind kind, QString *error) override;
    QString ended(Kind kind, const Loader &loader) override;
    void brokenOff(Kind kind) override;

private:
    Databases *m_databases;
    Origin m_origin = osc::database::BuiltOrigin;
};

#endif // DATABASEUPDATE_H
