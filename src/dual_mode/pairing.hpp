#pragma once

namespace dual_mode {

enum class Dial { None, Saved, Fresh };

// Discovery and its outgoing ACL are distinct from the saved-key boot path.
struct PairingAccess {
    bool ready;
    bool requested;
    bool scanning;
    bool found;
    Dial dial;

    constexpr bool fresh_pending() const {
        return requested || scanning || found || dial == Dial::Fresh;
    }

    constexpr bool accepts_incoming(bool connected) const {
        return ready && !fresh_pending() && dial == Dial::None && !connected;
    }

    constexpr bool accepts_acl(bool matching_outgoing, bool connected,
                               bool bonded) const {
        if (!ready || requested || connected) return false;
        if (scanning || found || dial != Dial::None) {
            return matching_outgoing && (dial == Dial::Fresh || bonded);
        }
        return bonded;
    }

    constexpr bool accepts_confirmation(bool current_acl) const {
        return dial == Dial::Fresh && current_acl;
    }
};

} // namespace dual_mode
