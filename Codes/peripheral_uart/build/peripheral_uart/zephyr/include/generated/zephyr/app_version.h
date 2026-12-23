#ifndef _APP_VERSION_H_
#define _APP_VERSION_H_

/* The template values come from cmake/modules/version.cmake
 * BUILD_VERSION related template values will be 'git describe',
 * alternatively user defined BUILD_VERSION.
 */

/* #undef ZEPHYR_VERSION_CODE */
/* #undef ZEPHYR_VERSION */

#define APPVERSION                   0x3040200
#define APP_VERSION_NUMBER           0x30402
#define APP_VERSION_MAJOR            3
#define APP_VERSION_MINOR            4
#define APP_PATCHLEVEL               2
#define APP_TWEAK                    0
#define APP_EXTRAVERSION             
#define APP_VERSION_STRING           "3.4.2"
#define APP_VERSION_EXTENDED_STRING  "3.4.2+0"
#define APP_VERSION_TWEAK_STRING     "3.4.2+0"

#define APP_BUILD_VERSION 946c4daff319


#endif /* _APP_VERSION_H_ */
