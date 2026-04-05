#ifndef EmbedSerialization_H
#define EmbedSerialization_H


#include "EmbedLibrary.h"


#ifdef __cplusplus
extern "C" {
#endif

#ifndef offsetof
#define offsetof(s, m) (uint32_t)((char*)(&((s*)0)->m))
#endif

void EmbedSerializationShowMessage(const char* filter_string, const char* fmt, ...);
uint32_t GetSum(uint8_t* d, uint32_t len);
typedef  uint32_t ptr_t;

typedef struct _SerializationManager
{

	uint32_t Index;
	uint8_t* Buf;
	uint32_t BufferLen;

}SerializationManager;


static inline void SerializeField(uint8_t* field_ptr, SerializationManager* sm, uint32_t field_width_define, uint32_t field_width_serialize)
{
	uint32_t maxlen = field_width_define >= field_width_serialize ? field_width_serialize : field_width_define;
#if Host_Endian==Little_Endian
	El_Memcpy(&sm->Buf[sm->Index], field_ptr, maxlen);
#else
	uint32_t maxlen = field_width_define >= field_width_serialize ? field_width_serialize : field_width_define;
	for (uint32_t i = 0; i < maxlen; i++)
	{
		sm->Buf[sm->Index + i] = field_ptr[maxlen - i - 1];
	}
#endif
	sm->Index += field_width_serialize;
}

static inline void DeserializeField(uint8_t* field_ptr, SerializationManager* sm, uint32_t field_width_define, uint32_t field_width_serialize)
{
	uint32_t maxlen = field_width_define >= field_width_serialize ? field_width_serialize : field_width_define;
#if Host_Endian==Little_Endian
	if (field_ptr != NULL)
		El_Memcpy(field_ptr, &sm->Buf[sm->Index], maxlen);
#else
	if (field_ptr != NULL)
	{
		for (uint32_t i = 0; i < maxlen; i++)
		{
			field_ptr[maxlen - i - 1] = sm->Buf[sm->Index + i];
		}
	}
#endif
	sm->Index += field_width_serialize;
}





#ifdef __cplusplus
}
#endif

#endif
