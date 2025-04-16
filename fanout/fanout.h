#pragma once

#include <cstdint>
#include <string>

#include <cactus/cactus.h>

uint64_t FanoutOfNormalHumanBeing(std::unique_ptr<cactus::IConn>& conn,
                                  const cactus::SocketAddress& address);

std::string Fanout(const cactus::SocketAddress& address);
