/* RideCast v2 companion extension. Existing UART framing/version unchanged. */
#ifndef RC_INFOTAINMENT_H
#define RC_INFOTAINMENT_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#define RC_INFO_EVENT 0x46U
#define RC_INFO_ACCEPT 0x60U
#define RC_INFO_REJECT 0x61U
#define RC_INFO_END 0x62U
#define RC_INFO_PLAY 0x63U
#define RC_INFO_PREV 0x64U
#define RC_INFO_NEXT 0x65U
#define RC_INFO_BACK 0x66U
#define RC_INFO_FORWARD 0x67U
#define RC_INFO_CLEAR 0x68U
#define RC_INFO_FAVORITES_ACK 0x69U
#define RC_INFO_PAIR_RESET 0x6AU
#define RC_INFO_POLICY_BASE 0x80U
#define RC_INFO_POLICY_LAST 0x83U
#define RC_INFO_POPUPS_OFF 0x84U
#define RC_INFO_POPUPS_ON 0x85U
#define RC_INFO_LIGHT 0x86U
#define RC_INFO_DARK 0x87U
#define RC_INFO_USER 0x88U
#define RC_INFO_DEBUG 0x89U
#define RC_INFO_REPLY_BASE 0x8AU
#define RC_INFO_REPLY_LAST 0x8CU
#define RC_INFO_CALL_SMS_BASE 0x8DU
#define RC_INFO_CALL_SMS_LAST 0x8FU
#define RC_INFO_VOL_DOWN 0x90U
#define RC_INFO_VOL_UP 0x91U
#define RC_INFO_DIAL_BASE 0x70U
#define RC_INFO_DIAL_LAST 0x79U
#define RC_INFO_MAX 124U
#define RC_INFO_MTU (RC_INFO_MAX+3U)
static inline bool rc_info_command(uint8_t id) { return (id>=RC_INFO_ACCEPT && id<=RC_INFO_PAIR_RESET)||(id>=RC_INFO_DIAL_BASE && id<=RC_INFO_DIAL_LAST)||(id>=RC_INFO_POLICY_BASE&&id<=RC_INFO_VOL_UP); }
static inline bool rc_info_text(const uint8_t *p,size_t n) {
    if(!p || !n || n>RC_INFO_MAX) return false;
    for(size_t i=0;i<n;i++) if(p[i]<32 || p[i]>126) return false;
    return true;
}
#endif
