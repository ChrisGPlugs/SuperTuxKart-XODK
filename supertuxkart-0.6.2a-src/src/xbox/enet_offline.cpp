// SuperTuxKart for XODK: ENet without a network (enet_offline/enet/enet.h says why).

#include "enet/enet.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {

int enet_initialize(void)
{
    printf("STK: networking disabled (ENet is not built for the Xbox)\n");
    return 0;
}

void enet_deinitialize(void) {}

int enet_address_set_host(ENetAddress *address, const char *)
{
    address->host = 0;
    return -1;
}

ENetHost *enet_host_create(const ENetAddress *, size_t, enet_uint32, enet_uint32)
{
    fprintf(stderr, "STK: no network on this build: cannot host or join a game\n");
    return NULL;
}

void enet_host_destroy(ENetHost *) {}
ENetPeer *enet_host_connect(ENetHost *, const ENetAddress *, size_t) { return NULL; }
int enet_host_service(ENetHost *, ENetEvent *event, enet_uint32)
{
    if (event)
        memset(event, 0, sizeof(*event));
    return 0;
}
void enet_host_flush(ENetHost *) {}

// Nothing can be connected, so nothing is ever sent: a packet given to a send is the caller's to free, as ENet frees
// sent packets itself.
void enet_host_broadcast(ENetHost *, enet_uint8, ENetPacket *packet) { enet_packet_destroy(packet); }
int enet_peer_send(ENetPeer *, enet_uint8, ENetPacket *packet)
{
    enet_packet_destroy(packet);
    return -1;
}
void enet_peer_reset(ENetPeer *) {}

ENetPacket *enet_packet_create(const void *data, size_t dataLength, enet_uint32 flags)
{
    ENetPacket *packet = static_cast<ENetPacket *>(malloc(sizeof(ENetPacket)));
    if (!packet)
        return NULL;
    packet->referenceCount = 0;
    packet->flags = flags;
    packet->dataLength = dataLength;
    packet->data = static_cast<enet_uint8 *>(malloc(dataLength ? dataLength : 1));
    if (!packet->data) {
        free(packet);
        return NULL;
    }
    if (data)
        memcpy(packet->data, data, dataLength);
    return packet;
}

void enet_packet_destroy(ENetPacket *packet)
{
    if (!packet)
        return;
    free(packet->data);
    free(packet);
}

} // extern "C"
