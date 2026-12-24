// Bluetooth LE game controllers, keyboards and mice for FM-16 OS: pairing,
// reconnection and HID over GATT, with no BlueZ. The kernel's management
// interface scans, pairs and reconnects bonded devices; this service reads
// each device's HID service over ATT and hands its reports to the kernel
// through /dev/uhid, so the input driver sees an ordinary gamepad, keyboard
// or mouse.
#pragma once
#include <memory>
#include <string>
#include <vector>

namespace pi {

class Bluetooth {
public:
    struct Controller {
        std::string name, address;
        bool connected = false;
    };
    // A device a search heard in pairing mode, waiting to be chosen.
    struct Found {
        std::string id;   // for pairWith(): address and address type
        std::string name; // as it calls itself, or what it is
        std::string kind; // keyboard, mouse, controller or device
        bool classic = false;
    };
    struct Status {
        bool ready = false;     // an adapter is powered and listening
        bool pairing = false;   // searching for or pairing with a device
        bool searching = false; // searching (pairing is also true)
        std::string message;    // for the menu, which wraps it
        std::vector<Controller> controllers;
        std::vector<Found> found; // in the order heard; kept after the search ends
        unsigned version = 0;     // changes whenever anything above does
    };

    // Starts the service thread. bondFile keeps pairings across restarts.
    void start(const std::string &bondFile);
    void pair();                               // search for devices in pairing mode
    void pairWith(const std::string &id);      // pair one that a search found
    void cancel();                             // stop searching or pairing
    void forget(const std::string &address);   // remove one bonded device
    Status status() const;
    Bluetooth();
    ~Bluetooth();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

} // namespace pi
