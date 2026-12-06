/* BLE companion bridge; never calls Wi-Fi or changes the map transport. */
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <errno.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/atomic.h>
#include <stdio.h>
#include <string.h>
#include "rc_esp_ble.h"
#include "rc_esp_uart.h"
#include "rc_infotainment.h"
#if defined(CONFIG_BT)
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#ifdef CONFIG_BT_SETTINGS
#include <zephyr/settings/settings.h>
#include <zephyr/devicetree.h>
BUILD_ASSERT(DT_NODE_EXISTS(DT_NODELABEL(storage_partition)), "Verify board storage partition for BLE bonds");
#endif
#define UUID_SERVICE BT_UUID_128_ENCODE(0x9b050001,0x731a,0x4e4a,0xa38b,0x50c78e12aa01)
#define UUID_RX BT_UUID_128_ENCODE(0x9b050002,0x731a,0x4e4a,0xa38b,0x50c78e12aa01)
#define UUID_TX BT_UUID_128_ENCODE(0x9b050003,0x731a,0x4e4a,0xa38b,0x50c78e12aa01)
static atomic_t ready, initialized, link_connected, pairing_pin, secured;
static bool subscription_ready(struct bt_conn *conn); /* PIN+1, zero means hidden */
struct event { uint16_t len; uint8_t bytes[RC_INFO_MAX]; };
K_MSGQ_DEFINE(info_queue,sizeof(struct event),24,4);
K_MSGQ_DEFINE(info_urgent,sizeof(struct event),8,4);
K_SEM_DEFINE(info_pending,0,32);
static void ccc_changed(const struct bt_gatt_attr *attr,uint16_t value) {
    ARG_UNUSED(attr); atomic_set(&ready,value==BT_GATT_CCC_NOTIFY && atomic_get(&secured)); if(value==BT_GATT_CCC_NOTIFY) atomic_clear(&pairing_pin);
    rc_esp_ble_report();
}
static ssize_t receive(struct bt_conn *conn,const struct bt_gatt_attr *attr,const void *buf,uint16_t len,uint16_t offset,uint8_t flags) {
    ARG_UNUSED(attr); ARG_UNUSED(flags);
    if(offset || !subscription_ready(conn) || !rc_info_text(buf,len)) return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
    atomic_set(&secured,1);atomic_set(&ready,1);
    struct event e={.len=len}; memcpy(e.bytes,buf,len);
    bool urgent=(len>=5&&!memcmp(buf,"CALL|",5))||(len>=4&&!memcmp(buf,"ACK|",4))||(len>=6&&!memcmp(buf,"ALERT|",6))||(len>=4&&!memcmp(buf,"SYS|",4))||(len>=7&&!memcmp(buf,"SMSCAP|",7))||(len>=7&&!memcmp(buf,"SMSRES|",7));
    if(k_msgq_put(urgent?&info_urgent:&info_queue,&e,K_NO_WAIT)) return BT_GATT_ERR(BT_ATT_ERR_INSUFFICIENT_RESOURCES);
    k_sem_give(&info_pending);
    return len;
}
BT_GATT_SERVICE_DEFINE(info_service,
    BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(UUID_SERVICE)),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(UUID_RX),BT_GATT_CHRC_WRITE,BT_GATT_PERM_WRITE_AUTHEN,NULL,receive,NULL),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(UUID_TX),BT_GATT_CHRC_NOTIFY,BT_GATT_PERM_NONE,NULL,NULL,NULL),
    BT_GATT_CCC(ccc_changed,BT_GATT_PERM_READ_AUTHEN|BT_GATT_PERM_WRITE_AUTHEN));
static bool subscription_ready(struct bt_conn *conn){return bt_conn_get_security(conn)>=BT_SECURITY_L3 && bt_gatt_is_subscribed(conn,&info_service.attrs[4],BT_GATT_CCC_NOTIFY);}
static const struct bt_data ad[]={BT_DATA_BYTES(BT_DATA_FLAGS,BT_LE_AD_GENERAL|BT_LE_AD_NO_BREDR),BT_DATA_BYTES(BT_DATA_UUID128_ALL,UUID_SERVICE)};
static const struct bt_data sd[]={BT_DATA(BT_DATA_NAME_COMPLETE,"RideCast",8)};
static void adv(struct k_work *w);
K_WORK_DELAYABLE_DEFINE(adv_work,adv);
static void adv(struct k_work *w) { ARG_UNUSED(w); int r=bt_le_adv_start(BT_LE_ADV_CONN_FAST_2,ad,ARRAY_SIZE(ad),sd,ARRAY_SIZE(sd)); if(r && r!=-EALREADY) k_work_reschedule(&adv_work,K_SECONDS(2)); }
static void connected(struct bt_conn *c,uint8_t err) { if(err){k_work_reschedule(&adv_work,K_SECONDS(1));return;} atomic_set(&link_connected,1); atomic_set(&secured,bt_conn_get_security(c)>=BT_SECURITY_L3); atomic_clear(&ready); atomic_clear(&pairing_pin); int r=bt_conn_set_security(c,BT_SECURITY_L3);if(r)printk("[BLE] security request %d\n",r); }
static void disconnected(struct bt_conn *c,uint8_t reason) { ARG_UNUSED(c);ARG_UNUSED(reason);atomic_clear(&link_connected);atomic_clear(&secured);atomic_clear(&ready);atomic_clear(&pairing_pin);k_msgq_purge(&info_queue);k_msgq_purge(&info_urgent);k_sem_reset(&info_pending);rc_esp_ble_report();k_work_reschedule(&adv_work,K_SECONDS(1)); }
static void security_changed(struct bt_conn *c,bt_security_t level,enum bt_security_err err){ if(err||level<BT_SECURITY_L3) { atomic_clear(&secured);atomic_clear(&ready);atomic_clear(&pairing_pin); rc_esp_uart_queue_status(eRcMsgBleStatus,RC_TRANSPORT_BLE,"pair:clear"); rc_esp_ble_report(); (void)bt_conn_disconnect(c,BT_HCI_ERR_AUTH_FAIL); } else { atomic_set(&secured,1);atomic_set(&ready,subscription_ready(c)); atomic_clear(&pairing_pin); rc_esp_uart_queue_status(eRcMsgBleStatus,RC_TRANSPORT_BLE,"pair:clear"); rc_esp_ble_report(); } }
static void pairing_refresh(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(pairing_work,pairing_refresh);
static atomic_t pairing_ticks;
static void pairing_refresh(struct k_work *work){ARG_UNUSED(work);if(!atomic_get(&pairing_pin))return;if(atomic_inc(&pairing_ticks)>=59){atomic_clear(&pairing_pin);rc_esp_uart_queue_status(eRcMsgBleStatus,RC_TRANSPORT_BLE,"pair:clear");rc_esp_ble_report();return;}rc_esp_ble_report();k_work_reschedule(&pairing_work,K_SECONDS(1));}
static void passkey(struct bt_conn *c,unsigned int key){ARG_UNUSED(c);atomic_set(&pairing_pin,key+1U);atomic_clear(&pairing_ticks);rc_esp_ble_report();k_work_reschedule(&pairing_work,K_MSEC(250));printk("[BLE] Pairing PIN queued for H7\n");}
static void cancel(struct bt_conn *c){ARG_UNUSED(c);atomic_clear(&pairing_pin);rc_esp_uart_queue_status(eRcMsgBleStatus,RC_TRANSPORT_BLE,"pair:clear");rc_esp_ble_report();printk("[BLE] Pairing cancelled\n");}
static struct bt_conn_auth_cb auth={.passkey_display=passkey,.cancel=cancel};
BT_CONN_CB_DEFINE(info_cb)={.connected=connected,.disconnected=disconnected,.security_changed=security_changed};
static void worker(void *a,void *b,void *c) { ARG_UNUSED(a);ARG_UNUSED(b);ARG_UNUSED(c); struct event e; while(1) {if(k_sem_take(&info_pending,K_FOREVER))continue;if(k_msgq_get(&info_urgent,&e,K_NO_WAIT)&&k_msgq_get(&info_queue,&e,K_NO_WAIT))continue;if(atomic_get(&ready)) rc_esp_uart_send_binary(eRcTypeData,RC_INFO_EVENT,RC_TRANSPORT_BLE,e.bytes,e.len,NULL);} }
/* K_THREAD_DEFINE allocates the worker stack and control block statically. */
K_THREAD_DEFINE(info_worker, CONFIG_RC_ESP_BLE_WORKER_STACK_SIZE,
                worker, NULL, NULL, NULL, 6, 0, 0);
int rc_esp_ble_init(void) { int r=bt_enable(NULL); if(r){printk("[BLE] init failed %d\n",r);return r;} r=bt_conn_auth_cb_register(&auth);if(r){printk("[BLE] auth callback failed %d\n",r);return r;}
#ifdef CONFIG_BT_SETTINGS
    r=settings_load();if(r){printk("[BLE] settings load failed %d\n",r);return r;}printk("[BLE] Persistent bond settings loaded\n");
#endif
    atomic_set(&initialized,1);k_work_reschedule(&adv_work,K_NO_WAIT);rc_esp_ble_report();return 0; }
void rc_esp_ble_report(void) {
    atomic_val_t pin=atomic_get(&pairing_pin);
    if(pin>0){char b[16];snprintf(b,sizeof(b),"pair:%06u",(unsigned)(pin-1));rc_esp_uart_queue_status(eRcMsgBleStatus,RC_TRANSPORT_BLE,b);return;}
    rc_esp_uart_queue_status(eRcMsgBleStatus,RC_TRANSPORT_BLE,atomic_get(&ready)?"connected":atomic_get(&link_connected)?"pairing":atomic_get(&initialized)?"disconnected":"disabled");
}
void rc_esp_ble_command(uint8_t id,uint16_t seq) {
    if(id==RC_INFO_PAIR_RESET){if(!atomic_get(&link_connected)) {int r=bt_unpair(BT_ID_DEFAULT,BT_ADDR_LE_ANY);printk("[BLE] Reset bonds: %d\n",r);}return;}
    char b[32]; int n=snprintf(b,sizeof(b),"CMD|%u|%u",seq,id);
    if(!atomic_get(&ready)||bt_gatt_notify(NULL,&info_service.attrs[4],b,n)) {n=snprintf(b,sizeof(b),"ACK|%u|0",seq);rc_esp_uart_send_binary(eRcTypeData,RC_INFO_EVENT,RC_TRANSPORT_BLE,(uint8_t*)b,n,NULL);}
}
#else
int rc_esp_ble_init(void){return 0;}
void rc_esp_ble_report(void){rc_esp_uart_queue_status(eRcMsgBleStatus,RC_TRANSPORT_BLE,"disabled");}
void rc_esp_ble_command(uint8_t id,uint16_t seq){(void)id;(void)seq;}
#endif
