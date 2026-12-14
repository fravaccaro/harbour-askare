#ifndef STUB_SECRET_H
#define STUB_SECRET_H

#include <QByteArray>
#include <QString>

namespace Sailfish {
namespace Secrets {

// Enough of the Sailfish Secrets types for the desktop test build of the
// session, which never talks to the real secret store.
class Secret
{
public:
    class Identifier
    {
    public:
        Identifier() {}
        Identifier(const QString &, const QString &, const QString &) {}
    };

    enum Type { TypeBlob };

    void setType(Type) {}
    void setData(const QByteArray &) {}
};

}
}

#endif
