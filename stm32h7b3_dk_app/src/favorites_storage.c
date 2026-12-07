/* Opt-in external partition only; never touches the application flash. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/flash.h>
#include <zephyr/fs/nvs.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include <stdio.h>
#include <stddef.h>
#include "favorites_storage.h"
#include "rc_map_protocol.h"
LOG_MODULE_REGISTER(rc_favs, LOG_LEVEL_INF);
#define RECORD_ID 1
#define MAGIC 0x52434632U
struct record { uint32_t magic,count; struct info_favorite f[10]; uint32_t crc; };
static struct nvs_fs fs;
static bool mounted, attempted;
K_MSGQ_DEFINE(favorites_jobs,sizeof(struct record),2,4);
static bool mount(void){
    if(attempted)return mounted;attempted=true;
    const struct flash_area *a;struct flash_pages_info page;
    if(flash_area_open(FIXED_PARTITION_ID(ridecast_storage),&a))return false;
    fs.flash_device=a->fa_dev;fs.offset=a->fa_off;
    int rc=flash_get_page_info_by_offs(a->fa_dev,a->fa_off,&page);
    if(!rc&&page.start_offset==a->fa_off&&page.size>=1024&&a->fa_size>=2*page.size){
        fs.sector_size=page.size;fs.sector_count=2;rc=nvs_mount(&fs);mounted=(rc==0);
    }
    flash_area_close(a);LOG_INF("Favorite storage %s",mounted?"mounted":"unavailable");return mounted;
}
bool favorites_load(struct info_favorite *f,unsigned *count){
    if(!mount())return false;struct record r={0};ssize_t n=nvs_read(&fs,RECORD_ID,&r,sizeof(r));
    if(n!=sizeof(r)||r.magic!=MAGIC||r.count>10||r.crc!=rc_map_crc32((uint8_t*)&r,offsetof(struct record,crc)))return false;
    for(unsigned i=0;i<r.count;i++){if(!memchr(r.f[i].name,0,sizeof(r.f[i].name))||!memchr(r.f[i].number,0,sizeof(r.f[i].number)))return false;}
    memcpy(f,r.f,r.count*sizeof(*f));*count=r.count;return true;
}
void favorites_save(const struct info_favorite *f,unsigned count){
    if(count>10||!mounted)return;struct record r={.magic=MAGIC,.count=count};
    for(unsigned i=0;i<count;i++){snprintf(r.f[i].name,sizeof(r.f[i].name),"%s",f[i].name);snprintf(r.f[i].number,sizeof(r.f[i].number),"%s",f[i].number);}
    r.crc=rc_map_crc32((uint8_t*)&r,offsetof(struct record,crc));if(k_msgq_put(&favorites_jobs,&r,K_NO_WAIT)){struct record old;(void)k_msgq_get(&favorites_jobs,&old,K_NO_WAIT);(void)k_msgq_put(&favorites_jobs,&r,K_NO_WAIT);}
}

static void save_worker(void *a,void *b,void *c){(void)a;(void)b;(void)c;struct record r;while(1){k_msgq_get(&favorites_jobs,&r,K_FOREVER);ssize_t n=nvs_write(&fs,RECORD_ID,&r,sizeof(r));if(n<0)LOG_ERR("Favorite storage write %d",(int)n);}}
K_THREAD_DEFINE(favorites_worker,2048,save_worker,NULL,NULL,NULL,8,0,0);
