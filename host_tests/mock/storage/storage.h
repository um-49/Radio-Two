/* Copyright (C) 2026 TuringMindset
 * SPDX-License-Identifier: GPL-3.0-only
 * See LICENSE at the project root for terms and warranty disclaimer.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#define APP_ASSETS_PATH(x) "/assets/" x
typedef struct {uint8_t data[64];size_t size;bool exists,fail;const uint8_t* asset;size_t asset_size;bool asset_fail;} Storage;
typedef struct {Storage* storage;bool write,opened,asset;size_t pos;} File;
enum {FSAM_READ,FSAM_WRITE,FSOM_OPEN_EXISTING,FSOM_CREATE_ALWAYS};
static inline File* storage_file_alloc(Storage* s){File* f=calloc(1,sizeof(*f));f->storage=s;return f;}
static inline bool storage_file_open(File* f,const char* p,int a,int m){(void)m;f->pos=0;f->asset=!strcmp(p,APP_ASSETS_PATH("intro.rta"));if(f->asset){f->opened=f->storage->asset&&!f->storage->asset_fail;return f->opened;}f->write=a==FSAM_WRITE;f->opened=!f->storage->fail&&(f->write||f->storage->exists);if(f->opened&&f->write){f->storage->size=0;f->storage->exists=true;}return f->opened;}
static inline size_t storage_file_size(File* f){return f->asset?f->storage->asset_size:f->storage->size;}
static inline size_t storage_file_read(File* f,void* p,size_t n){size_t size=storage_file_size(f);if(!f->opened||f->pos>size||n>size-f->pos||(f->asset&&f->storage->asset_fail))return 0;memcpy(p,(f->asset?f->storage->asset:f->storage->data)+f->pos,n);f->pos+=n;return n;}
static inline size_t storage_file_write(File* f,const void* p,size_t n){if(!f->opened||n>sizeof(f->storage->data))return 0;memcpy(f->storage->data,p,n);f->storage->size=n;return n;}
static inline bool storage_file_sync(File* f){return f->opened&&!f->storage->fail;}
static inline bool storage_file_close(File* f){f->opened=false;return !f->storage->fail;}
static inline void storage_file_free(File* f){free(f);}
static inline void storage_common_mkdir(Storage* s,const char* p){(void)s;(void)p;}

static inline bool storage_file_seek(File* f,uint32_t n,bool absolute){if(!f->opened)return false;size_t pos=absolute?n:f->pos+n;if(pos>storage_file_size(f))return false;f->pos=pos;return true;}
