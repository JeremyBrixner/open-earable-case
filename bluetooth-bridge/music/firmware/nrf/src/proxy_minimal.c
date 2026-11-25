/* SPDX-License-Identifier: Apache-2.0
 * Read/write helpers adapted from the OpenEarable devkit bridge proxy.c.
 * Music-only bring-up: read identity and control VCP; no sensor proxy/ATT hook.
 */
#include "adapter.h"
#include "proxy.h"
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
static K_MUTEX_DEFINE(io_mutex);
static K_SEM_DEFINE(io_done,0,1);
static volatile int io_error;
static uint8_t *io_data;
static size_t io_size,io_used;
static uint16_t discovered_handle;
static int remote_error(uint8_t e) { return e ? -(256+e) : 0; }
static uint8_t read_cb(struct bt_conn *conn, uint8_t err, struct bt_gatt_read_params *p,
                       const void *data, uint16_t len) {
    io_error = err;
    if (err || !data) {
        k_sem_give(&io_done);
        return BT_GATT_ITER_STOP;
    }
    size_t n = MIN(len, io_size - io_used);
    memcpy(io_data + io_used, data, n);
    io_used += n;
    if (io_used == io_size || p->handle_count == 0) {
        k_sem_give(&io_done);
        return BT_GATT_ITER_STOP;
    }
    return BT_GATT_ITER_CONTINUE;
}
static int read_value(struct bt_conn *conn, uint16_t handle, uint16_t offset,
                      const struct bt_uuid *uuid, void *data, size_t size) {
    k_mutex_lock(&io_mutex, K_FOREVER);
    k_sem_reset(&io_done);
    io_error = 0;
    io_data = data;
    io_size = size;
    io_used = 0;
    struct bt_gatt_read_params p = {.func = read_cb, .handle_count = uuid ? 0 : 1};
    if (uuid) {
        p.by_uuid.start_handle = 1;
        p.by_uuid.end_handle = 0xffff;
        p.by_uuid.uuid = uuid;
    } else {
        p.single.handle = handle;
        p.single.offset = offset;
    }
    int e = bt_gatt_read(conn, &p);
    if (!e && k_sem_take(&io_done, K_SECONDS(5))) {
        bt_gatt_cancel(conn, &p);
        e = -ETIMEDOUT;
    }
    if (!e)
        e = io_error ? remote_error(io_error) : (int)io_used;
    k_mutex_unlock(&io_mutex);
    return e;
}
int proxy_read_uuid(struct bt_conn *conn, const struct bt_uuid *uuid, void *data, size_t size) {
    return read_value(conn, 0, 0, uuid, data, size);
}
static void write_cb(struct bt_conn *conn, uint8_t err, struct bt_gatt_write_params *p) {
    io_error = err;
    k_sem_give(&io_done);
}
static int write_value(struct bt_conn *conn, uint16_t handle, const void *data, uint16_t len) {
    k_mutex_lock(&io_mutex, K_FOREVER);
    k_sem_reset(&io_done);
    io_error = 0;
    struct bt_gatt_write_params p = {
        .func = write_cb, .handle = handle, .data = data, .length = len};
    int e = bt_gatt_write(conn, &p);
    if (!e && k_sem_take(&io_done, K_SECONDS(5))) {
        bt_gatt_cancel(conn, &p);
        e = -ETIMEDOUT;
    }
    if (!e)
        e = remote_error(io_error);
    k_mutex_unlock(&io_mutex);
    return e;
}

static uint8_t discover_cb(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          struct bt_gatt_discover_params *params)
{
 if(attr) discovered_handle=((const struct bt_gatt_chrc *)attr->user_data)->value_handle;
 k_sem_give(&io_done);
 return BT_GATT_ITER_STOP;
}
static int find_char(struct bt_conn *conn,uint16_t value)
{
 struct bt_uuid_16 uuid=BT_UUID_INIT_16(value);
 struct bt_gatt_discover_params p={.uuid=&uuid.uuid,.func=discover_cb,
  .start_handle=1,.end_handle=0xffff,.type=BT_GATT_DISCOVER_CHARACTERISTIC};
 k_mutex_lock(&io_mutex,K_FOREVER);k_sem_reset(&io_done);discovered_handle=0;
 int e=bt_gatt_discover(conn,&p);
 if(!e && k_sem_take(&io_done,K_SECONDS(5))) {bt_gatt_cancel(conn,&p);e=-ETIMEDOUT;}
 if(!e)e=discovered_handle ? discovered_handle : -ENOENT;
 k_mutex_unlock(&io_mutex);return e;
}
int proxy_attach(unsigned peer,struct bt_conn *conn,char *name,size_t size)
{
 int n=proxy_read_uuid(conn,BT_UUID_GAP_DEVICE_NAME,name,size-1);
 if(n<0)return n;
 name[n]=0;
 return strncmp(name,"OpenEarable",11) ? -EPERM : 0;
}
int proxy_set_render_volume(unsigned peer,struct bt_conn *conn,uint8_t volume)
{
 int sh=find_char(conn,0x2b7d),ch=find_char(conn,0x2b7e);
 if(sh<0 || ch<0)return sh<0 ? sh : ch;
 uint8_t state[3];int e=read_value(conn,sh,0,NULL,state,sizeof(state));
 if(e!=sizeof(state))return e<0 ? e : -EPROTO;
 uint8_t set[]={0x04,state[2],volume};
 e=write_value(conn,ch,set,sizeof(set));if(e)return e;
 e=read_value(conn,sh,0,NULL,state,sizeof(state));
 if(e!=sizeof(state) || state[0]!=volume)return e<0 ? e : -EPROTO;
 e=0; /* A successful state read returns its byte count, not a write error. */
 if(state[1]){uint8_t cmd[]={0x06,state[2]};e=write_value(conn,ch,cmd,sizeof(cmd));}
 printk("VOLUME ear=%u value=%u result=%d\n",peer,volume,e);
 return e;
}
void proxy_init(void) {}
void proxy_reset(void) {}
void proxy_discard_pending(unsigned peer) {}
int proxy_advertise(unsigned n) { return 0; }
