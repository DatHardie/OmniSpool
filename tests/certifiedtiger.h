#ifndef CERTIFIEDTIGER_H
#define CERTIFIEDTIGER_H

#include "fakentag.h"

#include <OscTigerTag.h>

#include <QByteArray>
#include <QString>

// TigerTag+ signed with an own key
namespace certifiedtiger {

// For osc::tiger::setSignatureKey()
inline std::string key()
{
    return QByteArray::fromHex("AC91263E1617584EBCAC41CDE3DCE933F45301CE39FCA5572AFCCBADFA27D2D7"
                               "89B554F9BC6A826D30D962482879543C71C5E4DE2D26D9B6E397C83B7BD7F30F").toStdString();
}

// Tag and signature as in tst_corelib, tigerSignature()
inline FakeNtag tag()
{
    osc::tiger::Data d;
    d.kind = osc::tiger::Kind::Plus;
    d.product = 123456789;
    d.material = 38219;
    d.aspect1 = 104;
    d.diameter = osc::tiger::Diameter175;
    d.brand = 65535;
    d.color = {0x12, 0x34, 0x56};
    d.measure = d.available = 1000;
    d.nozzleMin = 200;
    d.nozzleMax = 230;
    d.bedMin = 50;
    d.bedMax = 60;
    d.dryTemp = 50;
    d.dryTime = 6;
    d.timestamp = 0x2F7A0A5C;
    d.message = "Test";
    QByteArray content = QByteArray::fromStdString(osc::tiger::build(d));
    content.replace(int(osc::tiger::FieldBytes), 64,
                    QByteArray::fromHex("485893E3F8EB76BB223C33B2640BA33B597BFF43AB67D36101D9B1C1A9184E5B"
                                        "A2EEB9B230B924BDCBB48377D3F8D30A541DEE9082E69B21B95D0B3B27868BBF"));
    FakeNtag tag(QStringLiteral("NTAG215"));
    tag.uid = QStringLiteral("04B1C2D3E4F506");
    tag.data.replace(0, content.size(), content);
    return tag;
}

} // namespace certifiedtiger

#endif // CERTIFIEDTIGER_H
