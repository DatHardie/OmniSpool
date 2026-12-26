#ifndef FAKEOSU_H
#define FAKEOSU_H

#include <OmniSpoolUpdate.h>
#include <OsuNet.h>
#include <OsuRelease.h>

#include <atomic>
#include <functional>
#include <string>

// OmniSpoolUpdate for the port of a display board
// Include in one source file of a program
namespace fakeosu {

inline std::function<osu::Answer(const std::string &address, const std::string &board, const std::function<bool()> &stop,
                                 osc::release::Offer *offer)> onLook;
inline std::function<osu::Answer(const osu::Firmware &firmware)> onInstall;
inline std::atomic<int> confirmed{0};

} // namespace fakeosu

osu::Answer osu::look(const std::string &address, const std::string &board, const std::function<bool()> &stop,
                      osc::release::Offer *offer)
{
    return fakeosu::onLook ? fakeosu::onLook(address, board, stop, offer) : osu::Answer();
}

osu::Answer osu::install(const osu::Firmware &firmware)
{
    return fakeosu::onInstall ? fakeosu::onInstall(firmware) : osu::Answer();
}

void osu::confirm()
{
    ++fakeosu::confirmed;
}

std::string osu::net::name()
{
    return "omnispool-1a2b3c";
}

#endif // FAKEOSU_H
