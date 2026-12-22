#ifndef VINET_I18N_H
#define VINET_I18N_H
#include "groups.h"
enum { VLANG_AUTO, VLANG_RU, VLANG_EN };
static inline const char *vinet_tr(unsigned lang,const char *en,const char *ru){return lang==VLANG_RU?ru:en;}
static inline const char *vinet_group_name(unsigned lang,unsigned k){
    switch(k){case VG_RUSSIAN:return vinet_tr(lang,"RUSSIAN","РУССКИЕ");case VG_RECORD:return "RECORD RADIO";
#ifdef VINET_UI_068_RELEASE
    case VG_DFM:return "DFM RADIO";
#endif
    case VG_CUSTOM:return vinet_tr(lang,"CUSTOM","ПОЛЬЗОВАТЕЛЬСКИЙ");default:return vinet_group_external_name(k);}
}
/* One stable identifier for each status/notice. None is zero for initialized state. */
typedef enum {VN_NONE,VN_SAVED,VN_INVALID,VN_DUPLICATE,VN_FULL,VN_READONLY,VN_IO,VN_SETTINGS_RO,VN_SETTINGS_FAIL,VN_NO_STATION,VN_TEXT_LONG,VN_IME_CLOSED,VN_IME_ERROR,VN_IME_UNAVAILABLE,VN_GROUP_READ,VN_CHANGED,VN_THEME,VN_LANGUAGE,VN_NEXT_PLAY,VN_LOG_RESTART,VN_LOG_SAVE_FAILED,VN_LOG_DISABLE_RESTART,VN_LOG_UNCHANGED} VinetNotice;
static inline const char *vinet_notice(unsigned lang,VinetNotice n){
    static const char *const en[]={"","SAVED","INVALID NAME OR URL","DUPLICATE URL","LIST FULL","PLAYLIST READ ONLY","SAVE FAILED - NO CHANGES","SETTINGS READ ONLY","SETTINGS SAVE FAILED","NO STATION SELECTED","TEXT TOO LONG","IME CLOSED - USE KEYBOARD","IME ERROR - USE KEYBOARD","IME UNAVAILABLE - USE KEYBOARD","PLAYLIST READ ERROR","LIST CHANGED - SEARCH AGAIN","THEME SAVED","LANGUAGE SAVED","APPLIES ON NEXT PLAY","LOGGING WILL START AFTER APP RESTART","FAILED TO SAVE LOGGING MODE","LOGGING WILL STOP AFTER APP RESTART","LOGGING MODE ALREADY ACTIVE"};
    static const char *const ru[]={"","СОХРАНЕНО","НЕКОРРЕКТНОЕ ИМЯ ИЛИ URL","URL УЖЕ ЕСТЬ","СПИСОК ЗАПОЛНЕН","СПИСОК ТОЛЬКО ДЛЯ ЧТЕНИЯ","ОШИБКА СОХРАНЕНИЯ","НАСТРОЙКИ ТОЛЬКО ДЛЯ ЧТЕНИЯ","ОШИБКА СОХРАНЕНИЯ НАСТРОЕК","СТАНЦИЯ НЕ ВЫБРАНА","СЛИШКОМ ДЛИННЫЙ ТЕКСТ","КЛАВИАТУРА ЗАКРЫТА","ОШИБКА КЛАВИАТУРЫ","КЛАВИАТУРА НЕДОСТУПНА","ОШИБКА ЧТЕНИЯ СПИСКА","СПИСОК ИЗМЕНИЛСЯ - ПОВТОРИТЕ ПОИСК","ТЕМА СОХРАНЕНА","ЯЗЫК СОХРАНЕН","ПРИМЕНИТСЯ ПРИ СЛЕДУЮЩЕМ ЗАПУСКЕ СТАНЦИИ","ЛОГИРОВАНИЕ ВКЛЮЧИТСЯ ПОСЛЕ ПЕРЕЗАПУСКА","ОШИБКА СОХРАНЕНИЯ РЕЖИМА ЛОГОВ","ЛОГИРОВАНИЕ ОТКЛЮЧИТСЯ ПОСЛЕ ПЕРЕЗАПУСКА","РЕЖИМ ЛОГИРОВАНИЯ УЖЕ ДЕЙСТВУЕТ"};
    return (unsigned)n<sizeof(en)/sizeof(en[0])?(lang==VLANG_RU?ru[n]:en[n]):"";
}
#endif
