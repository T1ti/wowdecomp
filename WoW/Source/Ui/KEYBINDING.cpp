#include "KEYBINDING.h"
#include <cstring>

// VERIFY: 4c0baa0c manual
// OFFSET: 0x0055E6A0
KEYBINDING::KEYBINDING() : flags(0) {
    memset(this->data, 0, sizeof(this->data));
}

// VERIFY: 890ceb18 auto
// OFFSET: 0x0055E130
KEYBINDING& KEYBINDING::operator=(const KEYBINDING& source) {
    this->flags = source.flags;

    for (int32_t i = 0; i < 4; i++) {
        this->data[i].m_index = source.data[i].m_index;
        this->data[i].m_command.Copy(source.data[i].m_command);
    }

    return *this;
}
