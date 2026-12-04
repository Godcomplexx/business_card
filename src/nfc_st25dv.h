#pragma once
#include <Arduino.h>

// ST25DV16K dynamic tag on the shared I2C bus (Wire must be started).
namespace nfc {

bool begin();                       // true if the chip answers on 0x57
bool readField(bool &on);           // FIELD_ON from EH_CTRL_Dyn (0x2002); false on I2C error
bool writeUri(const char *url);     // NDEF URI record ("https://..." prefixes compressed)
bool writeVCard(const char *text);  // NDEF MIME record text/vcard

}  // namespace nfc
