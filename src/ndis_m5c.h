#ifndef WCN_NDIS_M5C_H
#define WCN_NDIS_M5C_H
#include <stddef.h>
#include <stdint.h>

/* M5c3 step 2: what the 802.3 edge needs and can be tested without NDIS. */

/* SSID from a registry string (UTF-16): 1..32 bytes of UTF-8. Returns its length, 0 = refused
   (empty, too long, embedded NUL, unpaired surrogate). */
enum { WcnSsidMax = 32 };
unsigned WcnSsidFromUtf16(const uint16_t *text, size_t count, uint8_t out[WcnSsidMax]);

/* NDIS_PACKET_TYPE_* (checked against ndis.h in wdi_miniport.c) */
enum { WcnFilterDirected = 1, WcnFilterMulticast = 2, WcnFilterAllMulticast = 4, WcnFilterBroadcast = 8 };
enum { WcnEthDrop, WcnEthUnicast, WcnEthMulticast, WcnEthBroadcast, WcnEthClasses };
/* Destination against the packet filter: WcnEthDrop or the class of a frame that goes up. list: count * 6 bytes. */
int WcnEthFilter(const uint8_t dst[6], const uint8_t mac[6], uint32_t filter, const uint8_t *list, unsigned count);
#endif
