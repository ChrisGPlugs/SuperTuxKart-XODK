// SuperTuxKart for XODK: ENet's interface without a network.
//
// Networking is compiled out of the Xbox build: the bundled ENet (src/enet) is not built, and STK's network code
// (src/network), which only runs when a game is hosted or joined, builds against this header instead. It has the ENet
// types and the functions STK calls; enet_initialize succeeds (STK exits if it fails), and every attempt to host or
// connect fails, so NetworkManager stays in NW_NONE, its single-player mode. The menu does not offer networking anyway
// (data/stk_config.data: enable_networking #f). Packets still work in memory, so Message's serialisation runs as before.

#ifndef STK_XODK_ENET_OFFLINE_H
#define STK_XODK_ENET_OFFLINE_H

#include <stddef.h>
#include <stdint.h>

// As real ENet does on POSIX systems (enet/unix.h): STK takes htonl and friends from here.
#include <arpa/inet.h>

typedef uint32_t enet_uint32;
typedef uint16_t enet_uint16;
typedef uint8_t enet_uint8;

#define ENET_HOST_ANY 0
#define ENET_PACKET_FLAG_RELIABLE (1 << 0)

typedef struct _ENetAddress {
    enet_uint32 host;
    enet_uint16 port;
} ENetAddress;

typedef struct _ENetPacket {
    size_t referenceCount;
    enet_uint32 flags;
    enet_uint8 *data;
    size_t dataLength;
} ENetPacket;

typedef struct _ENetPeer {
    ENetAddress address;
    void *data;
} ENetPeer;

typedef struct _ENetHost ENetHost;

typedef enum {
    ENET_EVENT_TYPE_NONE = 0,
    ENET_EVENT_TYPE_CONNECT = 1,
    ENET_EVENT_TYPE_DISCONNECT = 2,
    ENET_EVENT_TYPE_RECEIVE = 3
} ENetEventType;

typedef struct _ENetEvent {
    ENetEventType type;
    ENetPeer *peer;
    enet_uint8 channelID;
    enet_uint32 data;
    ENetPacket *packet;
} ENetEvent;

#ifdef __cplusplus
extern "C" {
#endif

int enet_initialize(void);
void enet_deinitialize(void);
int enet_address_set_host(ENetAddress *address, const char *hostName);
ENetHost *enet_host_create(const ENetAddress *address, size_t peerCount, enet_uint32 incomingBandwidth,
                           enet_uint32 outgoingBandwidth);
void enet_host_destroy(ENetHost *host);
ENetPeer *enet_host_connect(ENetHost *host, const ENetAddress *address, size_t channelCount);
int enet_host_service(ENetHost *host, ENetEvent *event, enet_uint32 timeout);
void enet_host_flush(ENetHost *host);
void enet_host_broadcast(ENetHost *host, enet_uint8 channelID, ENetPacket *packet);
int enet_peer_send(ENetPeer *peer, enet_uint8 channelID, ENetPacket *packet);
void enet_peer_reset(ENetPeer *peer);
ENetPacket *enet_packet_create(const void *data, size_t dataLength, enet_uint32 flags);
void enet_packet_destroy(ENetPacket *packet);

#ifdef __cplusplus
}
#endif

#endif
