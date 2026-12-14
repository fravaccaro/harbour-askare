#ifndef STUB_SECRETMANAGER_H
#define STUB_SECRETMANAGER_H

#include <QString>

namespace Sailfish {
namespace Secrets {

// The session test never reaches the secret store; this only makes the header
// compile without the Sailfish SDK.
class SecretManager
{
public:
    enum UserInteractionMode { SystemInteraction };
    enum LockType { DeviceLock };
    static const char *DefaultEncryptedStoragePluginName;
};

}
}

#endif
