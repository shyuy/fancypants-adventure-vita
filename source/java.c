/*
 * The Java side of the game: every method that libmain.so looks up on its
 * MainActivity, plus System.nanoTime().
 */
#include <falso_jni/FalsoJNI.h>
#include <falso_jni/FalsoJNI_Impl.h>
#include <falso_jni/FalsoJNI_Logger.h>

#include <psp2/io/devctl.h>
#include <psp2/kernel/processmgr.h>

#include <pthread.h>
#include <stdio.h>
#include <string.h>

#include "utils/logger.h"

/* ---- SharedPreferences -------------------------------------------------- */

#define PREFS_PATH DATA_PATH "saves/preferences.txt"
#define PREFS_MAX 64

static struct { char key[64]; int value; } prefs[PREFS_MAX];
static int prefs_count = -1; // not loaded yet
static pthread_mutex_t prefs_lock = PTHREAD_MUTEX_INITIALIZER;

static void prefs_load(void) {
    if (prefs_count >= 0) return;
    prefs_count = 0;
    FILE *f = fopen(PREFS_PATH, "r");
    if (!f) return;
    while (prefs_count < PREFS_MAX &&
           fscanf(f, "%63s %d", prefs[prefs_count].key, &prefs[prefs_count].value) == 2)
        prefs_count++;
    fclose(f);
}

static int prefs_find(const char *key) {
    for (int i = 0; i < prefs_count; i++)
        if (strcmp(prefs[i].key, key) == 0) return i;
    return -1;
}

static jint getPreferencesInt(jmethodID id, va_list args) {
    jstring jkey = va_arg(args, jstring);
    int value = va_arg(args, int); // default
    const char *key = jni->GetStringUTFChars(&jni, jkey, NULL);

    pthread_mutex_lock(&prefs_lock);
    prefs_load();
    int i = prefs_find(key);
    if (i >= 0) value = prefs[i].value;
    pthread_mutex_unlock(&prefs_lock);

    l_debug("getPreferencesInt(%s): %i", key, value);
    jni->ReleaseStringUTFChars(&jni, jkey, (char *)key);
    return value;
}

static void setPreferencesInt(jmethodID id, va_list args) {
    jstring jkey = va_arg(args, jstring);
    int value = va_arg(args, int);
    const char *key = jni->GetStringUTFChars(&jni, jkey, NULL);
    l_debug("setPreferencesInt(%s, %i)", key, value);

    pthread_mutex_lock(&prefs_lock);
    prefs_load();
    int i = prefs_find(key);
    if (i < 0 && prefs_count < PREFS_MAX) {
        i = prefs_count++;
        snprintf(prefs[i].key, sizeof(prefs[i].key), "%s", key);
    }
    if (i >= 0) prefs[i].value = value;
    FILE *f = fopen(PREFS_PATH, "w");
    if (f) {
        for (i = 0; i < prefs_count; i++)
            fprintf(f, "%s %d\n", prefs[i].key, prefs[i].value);
        fclose(f);
    } else {
        l_error("Could not write %s", PREFS_PATH);
    }
    pthread_mutex_unlock(&prefs_lock);

    jni->ReleaseStringUTFChars(&jni, jkey, (char *)key);
}

/* ---- Everything else ---------------------------------------------------- */

static jlong nanoTime(jmethodID id, va_list args) {
    return (jlong)sceKernelGetProcessTimeWide() * 1000;
}

static jlong getAvailableSpace(jmethodID id, va_list args) {
    SceIoDevInfo info;
    memset(&info, 0, sizeof(info));
    if (sceIoDevctl("ux0:", 0x3001, NULL, 0, &info, sizeof(info)) < 0)
        return 1024LL * 1024 * 1024;
    return (jlong)info.free_size;
}

// Ads, purchases and Google Play don't exist here. Purchases are reported as
// "not owned", because the port has no way to check them.
static jboolean retFalse(jmethodID id, va_list args) { return JNI_FALSE; }
static void nop(jmethodID id, va_list args) { }

enum {
    M_getPreferencesInt = 1, M_setPreferencesInt, M_nanoTime, M_getAvailableSpace,
    M_retFalse, M_nop,
};

NameToMethodID nameToMethodId[] = {
    { M_getPreferencesInt, "getPreferencesInt", METHOD_TYPE_INT },
    { M_setPreferencesInt, "setPreferencesInt", METHOD_TYPE_VOID },
    { M_nanoTime, "nanoTime", METHOD_TYPE_LONG },
    { M_getAvailableSpace, "getAvailableSpace", METHOD_TYPE_LONG },

    { M_retFalse, "canMakePurchases", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "getShowSignIn", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "hasActiveTransactions", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "isPremiumUnlocked", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "isRewardReady", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "isRewardedAdLoaded", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "isWardrobeUnlocked", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "isWorld1Unlocked", METHOD_TYPE_BOOLEAN },
    { M_retFalse, "isWorld2Unlocked", METHOD_TYPE_BOOLEAN },

    { M_nop, "buyPremium", METHOD_TYPE_VOID },
    { M_nop, "buyWardrobe", METHOD_TYPE_VOID },
    { M_nop, "buyWorld1", METHOD_TYPE_VOID },
    { M_nop, "buyWorld2", METHOD_TYPE_VOID },
    { M_nop, "consumePurchases", METHOD_TYPE_VOID },
    { M_nop, "consumeReward", METHOD_TYPE_VOID },
    { M_nop, "hideLoadingDialog", METHOD_TYPE_VOID },
    { M_nop, "moreGames", METHOD_TYPE_VOID },
    { M_nop, "presentInterstitial", METHOD_TYPE_VOID },
    { M_nop, "presentRewarded", METHOD_TYPE_VOID },
    { M_nop, "rateApp", METHOD_TYPE_VOID },
    { M_nop, "showAchievements", METHOD_TYPE_VOID },
    { M_nop, "showLeaderboard", METHOD_TYPE_VOID },
    { M_nop, "showLoadingDialog", METHOD_TYPE_VOID },
    { M_nop, "showNyxQuestAd", METHOD_TYPE_VOID },
    { M_nop, "showPrivacy", METHOD_TYPE_VOID },
    { M_nop, "signInToGooglePlay", METHOD_TYPE_VOID },
    { M_nop, "signOutFromGooglePlay", METHOD_TYPE_VOID },
    { M_nop, "submitLeaderboard", METHOD_TYPE_VOID },
    { M_nop, "unlockAchievement", METHOD_TYPE_VOID },
};

MethodsBoolean methodsBoolean[] = { { M_retFalse, retFalse } };
MethodsInt methodsInt[] = { { M_getPreferencesInt, getPreferencesInt } };
MethodsLong methodsLong[] = {
    { M_nanoTime, nanoTime },
    { M_getAvailableSpace, getAvailableSpace },
};
MethodsVoid methodsVoid[] = {
    { M_setPreferencesInt, setPreferencesInt },
    { M_nop, nop },
};
MethodsByte methodsByte[] = {};
MethodsChar methodsChar[] = {};
MethodsDouble methodsDouble[] = {};
MethodsFloat methodsFloat[] = {};
MethodsObject methodsObject[] = {};
MethodsShort methodsShort[] = {};

NameToFieldID nameToFieldId[] = {};
FieldsObject fieldsObject[] = {};
FieldsBoolean fieldsBoolean[] = {};
FieldsByte fieldsByte[] = {};
FieldsChar fieldsChar[] = {};
FieldsDouble fieldsDouble[] = {};
FieldsFloat fieldsFloat[] = {};
FieldsInt fieldsInt[] = {};
FieldsLong fieldsLong[] = {};
FieldsShort fieldsShort[] = {};

__FALSOJNI_IMPL_CONTAINER_SIZES
