#pragma once
/*
 * jni_mini.h - Minimal JNI header for C++ injectable DLLs.
 * Binary-compatible with Oracle/OpenJDK JNI ABI.
 * All function pointer slots in JNINativeInterface_ are laid out
 * exactly as specified in the JNI specification (229 entries).
 */

#include <stdarg.h>

// ---------------------------------------------------------------------------
// Basic JNI types
// ---------------------------------------------------------------------------
typedef unsigned char   jboolean;
typedef signed char     jbyte;
typedef unsigned short  jchar;
typedef short           jshort;
typedef int             jint;
typedef long long       jlong;
typedef float           jfloat;
typedef double          jdouble;
typedef jint            jsize;

// ---------------------------------------------------------------------------
// Object handle types
// ---------------------------------------------------------------------------
struct _jobject {};
typedef _jobject* jobject;
typedef jobject jclass;
typedef jobject jstring;
typedef jobject jarray;
typedef jobject jobjectArray;
typedef jobject jbooleanArray;
typedef jobject jbyteArray;
typedef jobject jcharArray;
typedef jobject jshortArray;
typedef jobject jintArray;
typedef jobject jlongArray;
typedef jobject jfloatArray;
typedef jobject jdoubleArray;
typedef jobject jthrowable;
typedef jobject jweak;

// ---------------------------------------------------------------------------
// Method / Field IDs
// ---------------------------------------------------------------------------
struct _jmethodID {};
typedef _jmethodID* jmethodID;

struct _jfieldID {};
typedef _jfieldID* jfieldID;

// ---------------------------------------------------------------------------
// jvalue union
// ---------------------------------------------------------------------------
union jvalue {
    jboolean z;
    jbyte    b;
    jchar    c;
    jshort   s;
    jint     i;
    jlong    j;
    jfloat   f;
    jdouble  d;
    jobject  l;
};

// ---------------------------------------------------------------------------
// Constants
// ---------------------------------------------------------------------------
#define JNI_OK           0
#define JNI_ERR         (-1)
#define JNI_EDETACHED   (-2)
#define JNI_EVERSION    (-3)
#define JNI_FALSE        0
#define JNI_TRUE         1
#define JNI_VERSION_1_8  0x00010008

#define JNICALL __stdcall

// ---------------------------------------------------------------------------
// Reference types
// ---------------------------------------------------------------------------
enum jobjectRefType {
    JNIInvalidRefType    = 0,
    JNILocalRefType      = 1,
    JNIGlobalRefType     = 2,
    JNIWeakGlobalRefType = 3
};

// ---------------------------------------------------------------------------
// Forward declarations
// ---------------------------------------------------------------------------
struct JNINativeInterface_;
struct JNIEnv_;
struct JNIInvokeInterface_;
struct JavaVM_;

typedef JNIEnv_  JNIEnv;
typedef JavaVM_  JavaVM;

// ---------------------------------------------------------------------------
// JNINativeInterface_ -- the core JNI function table (229 entries)
// Every slot MUST be in the correct ordinal position to match the ABI.
// ---------------------------------------------------------------------------
struct JNINativeInterface_ {
    // 0-3: reserved
    void* reserved0;
    void* reserved1;
    void* reserved2;
    void* reserved3;

    // 4
    jint        (JNICALL *GetVersion)(JNIEnv*);

    // 5-6
    jclass      (JNICALL *DefineClass)(JNIEnv*, const char*, jobject, const jbyte*, jsize);
    jclass      (JNICALL *FindClass)(JNIEnv*, const char*);

    // 7-9
    jmethodID   (JNICALL *FromReflectedMethod)(JNIEnv*, jobject);
    jfieldID    (JNICALL *FromReflectedField)(JNIEnv*, jobject);
    jobject     (JNICALL *ToReflectedMethod)(JNIEnv*, jclass, jmethodID, jboolean);

    // 10-11
    jclass      (JNICALL *GetSuperclass)(JNIEnv*, jclass);
    jboolean    (JNICALL *IsAssignableFrom)(JNIEnv*, jclass, jclass);

    // 12
    jobject     (JNICALL *ToReflectedField)(JNIEnv*, jclass, jfieldID, jboolean);

    // 13-14
    jint        (JNICALL *Throw)(JNIEnv*, jthrowable);
    jint        (JNICALL *ThrowNew)(JNIEnv*, jclass, const char*);

    // 15-17
    jthrowable  (JNICALL *ExceptionOccurred)(JNIEnv*);
    void        (JNICALL *ExceptionDescribe)(JNIEnv*);
    void        (JNICALL *ExceptionClear)(JNIEnv*);

    // 18
    void        (JNICALL *FatalError)(JNIEnv*, const char*);

    // 19-20
    jint        (JNICALL *PushLocalFrame)(JNIEnv*, jint);
    jobject     (JNICALL *PopLocalFrame)(JNIEnv*, jobject);

    // 21-23
    jobject     (JNICALL *NewGlobalRef)(JNIEnv*, jobject);
    void        (JNICALL *DeleteGlobalRef)(JNIEnv*, jobject);
    void        (JNICALL *DeleteLocalRef)(JNIEnv*, jobject);

    // 24
    jboolean    (JNICALL *IsSameObject)(JNIEnv*, jobject, jobject);

    // 25-26
    jobject     (JNICALL *NewLocalRef)(JNIEnv*, jobject);
    jint        (JNICALL *EnsureLocalCapacity)(JNIEnv*, jint);

    // 27
    jobject     (JNICALL *AllocObject)(JNIEnv*, jclass);

    // 28-30: NewObject variants
    jobject     (JNICALL *NewObject)(JNIEnv*, jclass, jmethodID, ...);
    jobject     (JNICALL *NewObjectV)(JNIEnv*, jclass, jmethodID, va_list);
    jobject     (JNICALL *NewObjectA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 31-32
    jclass      (JNICALL *GetObjectClass)(JNIEnv*, jobject);
    jboolean    (JNICALL *IsInstanceOf)(JNIEnv*, jobject, jclass);

    // 33
    jmethodID   (JNICALL *GetMethodID)(JNIEnv*, jclass, const char*, const char*);

    // 34-36: CallObjectMethod
    jobject     (JNICALL *CallObjectMethod)(JNIEnv*, jobject, jmethodID, ...);
    jobject     (JNICALL *CallObjectMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jobject     (JNICALL *CallObjectMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 37-39: CallBooleanMethod
    jboolean    (JNICALL *CallBooleanMethod)(JNIEnv*, jobject, jmethodID, ...);
    jboolean    (JNICALL *CallBooleanMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jboolean    (JNICALL *CallBooleanMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 40-42: CallByteMethod
    jbyte       (JNICALL *CallByteMethod)(JNIEnv*, jobject, jmethodID, ...);
    jbyte       (JNICALL *CallByteMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jbyte       (JNICALL *CallByteMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 43-45: CallCharMethod
    jchar       (JNICALL *CallCharMethod)(JNIEnv*, jobject, jmethodID, ...);
    jchar       (JNICALL *CallCharMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jchar       (JNICALL *CallCharMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 46-48: CallShortMethod
    jshort      (JNICALL *CallShortMethod)(JNIEnv*, jobject, jmethodID, ...);
    jshort      (JNICALL *CallShortMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jshort      (JNICALL *CallShortMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 49-51: CallIntMethod
    jint        (JNICALL *CallIntMethod)(JNIEnv*, jobject, jmethodID, ...);
    jint        (JNICALL *CallIntMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jint        (JNICALL *CallIntMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 52-54: CallLongMethod
    jlong       (JNICALL *CallLongMethod)(JNIEnv*, jobject, jmethodID, ...);
    jlong       (JNICALL *CallLongMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jlong       (JNICALL *CallLongMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 55-57: CallFloatMethod
    jfloat      (JNICALL *CallFloatMethod)(JNIEnv*, jobject, jmethodID, ...);
    jfloat      (JNICALL *CallFloatMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jfloat      (JNICALL *CallFloatMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 58-60: CallDoubleMethod
    jdouble     (JNICALL *CallDoubleMethod)(JNIEnv*, jobject, jmethodID, ...);
    jdouble     (JNICALL *CallDoubleMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    jdouble     (JNICALL *CallDoubleMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 61-63: CallVoidMethod
    void        (JNICALL *CallVoidMethod)(JNIEnv*, jobject, jmethodID, ...);
    void        (JNICALL *CallVoidMethodV)(JNIEnv*, jobject, jmethodID, va_list);
    void        (JNICALL *CallVoidMethodA)(JNIEnv*, jobject, jmethodID, const jvalue*);

    // 64-66: CallNonvirtualObjectMethod
    jobject     (JNICALL *CallNonvirtualObjectMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jobject     (JNICALL *CallNonvirtualObjectMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jobject     (JNICALL *CallNonvirtualObjectMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 67-69: CallNonvirtualBooleanMethod
    jboolean    (JNICALL *CallNonvirtualBooleanMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jboolean    (JNICALL *CallNonvirtualBooleanMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jboolean    (JNICALL *CallNonvirtualBooleanMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 70-72: CallNonvirtualByteMethod
    jbyte       (JNICALL *CallNonvirtualByteMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jbyte       (JNICALL *CallNonvirtualByteMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jbyte       (JNICALL *CallNonvirtualByteMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 73-75: CallNonvirtualCharMethod
    jchar       (JNICALL *CallNonvirtualCharMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jchar       (JNICALL *CallNonvirtualCharMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jchar       (JNICALL *CallNonvirtualCharMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 76-78: CallNonvirtualShortMethod
    jshort      (JNICALL *CallNonvirtualShortMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jshort      (JNICALL *CallNonvirtualShortMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jshort      (JNICALL *CallNonvirtualShortMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 79-81: CallNonvirtualIntMethod
    jint        (JNICALL *CallNonvirtualIntMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jint        (JNICALL *CallNonvirtualIntMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jint        (JNICALL *CallNonvirtualIntMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 82-84: CallNonvirtualLongMethod
    jlong       (JNICALL *CallNonvirtualLongMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jlong       (JNICALL *CallNonvirtualLongMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jlong       (JNICALL *CallNonvirtualLongMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 85-87: CallNonvirtualFloatMethod
    jfloat      (JNICALL *CallNonvirtualFloatMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jfloat      (JNICALL *CallNonvirtualFloatMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jfloat      (JNICALL *CallNonvirtualFloatMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 88-90: CallNonvirtualDoubleMethod
    jdouble     (JNICALL *CallNonvirtualDoubleMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    jdouble     (JNICALL *CallNonvirtualDoubleMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    jdouble     (JNICALL *CallNonvirtualDoubleMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 91-93: CallNonvirtualVoidMethod
    void        (JNICALL *CallNonvirtualVoidMethod)(JNIEnv*, jobject, jclass, jmethodID, ...);
    void        (JNICALL *CallNonvirtualVoidMethodV)(JNIEnv*, jobject, jclass, jmethodID, va_list);
    void        (JNICALL *CallNonvirtualVoidMethodA)(JNIEnv*, jobject, jclass, jmethodID, const jvalue*);

    // 94
    jfieldID    (JNICALL *GetFieldID)(JNIEnv*, jclass, const char*, const char*);

    // 95-104: Get<Type>Field
    jobject     (JNICALL *GetObjectField)(JNIEnv*, jobject, jfieldID);
    jboolean    (JNICALL *GetBooleanField)(JNIEnv*, jobject, jfieldID);
    jbyte       (JNICALL *GetByteField)(JNIEnv*, jobject, jfieldID);
    jchar       (JNICALL *GetCharField)(JNIEnv*, jobject, jfieldID);
    jshort      (JNICALL *GetShortField)(JNIEnv*, jobject, jfieldID);
    jint        (JNICALL *GetIntField)(JNIEnv*, jobject, jfieldID);
    jlong       (JNICALL *GetLongField)(JNIEnv*, jobject, jfieldID);
    jfloat      (JNICALL *GetFloatField)(JNIEnv*, jobject, jfieldID);
    jdouble     (JNICALL *GetDoubleField)(JNIEnv*, jobject, jfieldID);

    // 104-113: Set<Type>Field
    void        (JNICALL *SetObjectField)(JNIEnv*, jobject, jfieldID, jobject);
    void        (JNICALL *SetBooleanField)(JNIEnv*, jobject, jfieldID, jboolean);
    void        (JNICALL *SetByteField)(JNIEnv*, jobject, jfieldID, jbyte);
    void        (JNICALL *SetCharField)(JNIEnv*, jobject, jfieldID, jchar);
    void        (JNICALL *SetShortField)(JNIEnv*, jobject, jfieldID, jshort);
    void        (JNICALL *SetIntField)(JNIEnv*, jobject, jfieldID, jint);
    void        (JNICALL *SetLongField)(JNIEnv*, jobject, jfieldID, jlong);
    void        (JNICALL *SetFloatField)(JNIEnv*, jobject, jfieldID, jfloat);
    void        (JNICALL *SetDoubleField)(JNIEnv*, jobject, jfieldID, jdouble);

    // 113
    jmethodID   (JNICALL *GetStaticMethodID)(JNIEnv*, jclass, const char*, const char*);

    // 114-116: CallStaticObjectMethod
    jobject     (JNICALL *CallStaticObjectMethod)(JNIEnv*, jclass, jmethodID, ...);
    jobject     (JNICALL *CallStaticObjectMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jobject     (JNICALL *CallStaticObjectMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 117-119: CallStaticBooleanMethod
    jboolean    (JNICALL *CallStaticBooleanMethod)(JNIEnv*, jclass, jmethodID, ...);
    jboolean    (JNICALL *CallStaticBooleanMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jboolean    (JNICALL *CallStaticBooleanMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 120-122: CallStaticByteMethod
    jbyte       (JNICALL *CallStaticByteMethod)(JNIEnv*, jclass, jmethodID, ...);
    jbyte       (JNICALL *CallStaticByteMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jbyte       (JNICALL *CallStaticByteMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 123-125: CallStaticCharMethod
    jchar       (JNICALL *CallStaticCharMethod)(JNIEnv*, jclass, jmethodID, ...);
    jchar       (JNICALL *CallStaticCharMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jchar       (JNICALL *CallStaticCharMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 126-128: CallStaticShortMethod
    jshort      (JNICALL *CallStaticShortMethod)(JNIEnv*, jclass, jmethodID, ...);
    jshort      (JNICALL *CallStaticShortMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jshort      (JNICALL *CallStaticShortMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 129-131: CallStaticIntMethod
    jint        (JNICALL *CallStaticIntMethod)(JNIEnv*, jclass, jmethodID, ...);
    jint        (JNICALL *CallStaticIntMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jint        (JNICALL *CallStaticIntMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 132-134: CallStaticLongMethod
    jlong       (JNICALL *CallStaticLongMethod)(JNIEnv*, jclass, jmethodID, ...);
    jlong       (JNICALL *CallStaticLongMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jlong       (JNICALL *CallStaticLongMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 135-137: CallStaticFloatMethod
    jfloat      (JNICALL *CallStaticFloatMethod)(JNIEnv*, jclass, jmethodID, ...);
    jfloat      (JNICALL *CallStaticFloatMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jfloat      (JNICALL *CallStaticFloatMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 138-140: CallStaticDoubleMethod
    jdouble     (JNICALL *CallStaticDoubleMethod)(JNIEnv*, jclass, jmethodID, ...);
    jdouble     (JNICALL *CallStaticDoubleMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    jdouble     (JNICALL *CallStaticDoubleMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 141-143: CallStaticVoidMethod
    void        (JNICALL *CallStaticVoidMethod)(JNIEnv*, jclass, jmethodID, ...);
    void        (JNICALL *CallStaticVoidMethodV)(JNIEnv*, jclass, jmethodID, va_list);
    void        (JNICALL *CallStaticVoidMethodA)(JNIEnv*, jclass, jmethodID, const jvalue*);

    // 144
    jfieldID    (JNICALL *GetStaticFieldID)(JNIEnv*, jclass, const char*, const char*);

    // 145-153: GetStatic<Type>Field
    jobject     (JNICALL *GetStaticObjectField)(JNIEnv*, jclass, jfieldID);
    jboolean    (JNICALL *GetStaticBooleanField)(JNIEnv*, jclass, jfieldID);
    jbyte       (JNICALL *GetStaticByteField)(JNIEnv*, jclass, jfieldID);
    jchar       (JNICALL *GetStaticCharField)(JNIEnv*, jclass, jfieldID);
    jshort      (JNICALL *GetStaticShortField)(JNIEnv*, jclass, jfieldID);
    jint        (JNICALL *GetStaticIntField)(JNIEnv*, jclass, jfieldID);
    jlong       (JNICALL *GetStaticLongField)(JNIEnv*, jclass, jfieldID);
    jfloat      (JNICALL *GetStaticFloatField)(JNIEnv*, jclass, jfieldID);
    jdouble     (JNICALL *GetStaticDoubleField)(JNIEnv*, jclass, jfieldID);

    // 154-162: SetStatic<Type>Field
    void        (JNICALL *SetStaticObjectField)(JNIEnv*, jclass, jfieldID, jobject);
    void        (JNICALL *SetStaticBooleanField)(JNIEnv*, jclass, jfieldID, jboolean);
    void        (JNICALL *SetStaticByteField)(JNIEnv*, jclass, jfieldID, jbyte);
    void        (JNICALL *SetStaticCharField)(JNIEnv*, jclass, jfieldID, jchar);
    void        (JNICALL *SetStaticShortField)(JNIEnv*, jclass, jfieldID, jshort);
    void        (JNICALL *SetStaticIntField)(JNIEnv*, jclass, jfieldID, jint);
    void        (JNICALL *SetStaticLongField)(JNIEnv*, jclass, jfieldID, jlong);
    void        (JNICALL *SetStaticFloatField)(JNIEnv*, jclass, jfieldID, jfloat);
    void        (JNICALL *SetStaticDoubleField)(JNIEnv*, jclass, jfieldID, jdouble);

    // 163-164: String
    jstring     (JNICALL *NewString)(JNIEnv*, const jchar*, jsize);
    jsize       (JNICALL *GetStringLength)(JNIEnv*, jstring);

    // 165-166
    const jchar*(JNICALL *GetStringChars)(JNIEnv*, jstring, jboolean*);
    void        (JNICALL *ReleaseStringChars)(JNIEnv*, jstring, const jchar*);

    // 167-168: UTF String
    jstring     (JNICALL *NewStringUTF)(JNIEnv*, const char*);
    jsize       (JNICALL *GetStringUTFLength)(JNIEnv*, jstring);

    // 169-170
    const char* (JNICALL *GetStringUTFChars)(JNIEnv*, jstring, jboolean*);
    void        (JNICALL *ReleaseStringUTFChars)(JNIEnv*, jstring, const char*);

    // 171
    jsize       (JNICALL *GetArrayLength)(JNIEnv*, jarray);

    // 172-174: Object arrays
    jobjectArray(JNICALL *NewObjectArray)(JNIEnv*, jsize, jclass, jobject);
    jobject     (JNICALL *GetObjectArrayElement)(JNIEnv*, jobjectArray, jsize);
    void        (JNICALL *SetObjectArrayElement)(JNIEnv*, jobjectArray, jsize, jobject);

    // 175-182: New<Type>Array
    jbooleanArray (JNICALL *NewBooleanArray)(JNIEnv*, jsize);
    jbyteArray    (JNICALL *NewByteArray)(JNIEnv*, jsize);
    jcharArray    (JNICALL *NewCharArray)(JNIEnv*, jsize);
    jshortArray   (JNICALL *NewShortArray)(JNIEnv*, jsize);
    jintArray     (JNICALL *NewIntArray)(JNIEnv*, jsize);
    jlongArray    (JNICALL *NewLongArray)(JNIEnv*, jsize);
    jfloatArray   (JNICALL *NewFloatArray)(JNIEnv*, jsize);
    jdoubleArray  (JNICALL *NewDoubleArray)(JNIEnv*, jsize);

    // 183-190: Get<Type>ArrayElements
    jboolean*   (JNICALL *GetBooleanArrayElements)(JNIEnv*, jbooleanArray, jboolean*);
    jbyte*      (JNICALL *GetByteArrayElements)(JNIEnv*, jbyteArray, jboolean*);
    jchar*      (JNICALL *GetCharArrayElements)(JNIEnv*, jcharArray, jboolean*);
    jshort*     (JNICALL *GetShortArrayElements)(JNIEnv*, jshortArray, jboolean*);
    jint*       (JNICALL *GetIntArrayElements)(JNIEnv*, jintArray, jboolean*);
    jlong*      (JNICALL *GetLongArrayElements)(JNIEnv*, jlongArray, jboolean*);
    jfloat*     (JNICALL *GetFloatArrayElements)(JNIEnv*, jfloatArray, jboolean*);
    jdouble*    (JNICALL *GetDoubleArrayElements)(JNIEnv*, jdoubleArray, jboolean*);

    // 191-198: Release<Type>ArrayElements
    void        (JNICALL *ReleaseBooleanArrayElements)(JNIEnv*, jbooleanArray, jboolean*, jint);
    void        (JNICALL *ReleaseByteArrayElements)(JNIEnv*, jbyteArray, jbyte*, jint);
    void        (JNICALL *ReleaseCharArrayElements)(JNIEnv*, jcharArray, jchar*, jint);
    void        (JNICALL *ReleaseShortArrayElements)(JNIEnv*, jshortArray, jshort*, jint);
    void        (JNICALL *ReleaseIntArrayElements)(JNIEnv*, jintArray, jint*, jint);
    void        (JNICALL *ReleaseLongArrayElements)(JNIEnv*, jlongArray, jlong*, jint);
    void        (JNICALL *ReleaseFloatArrayElements)(JNIEnv*, jfloatArray, jfloat*, jint);
    void        (JNICALL *ReleaseDoubleArrayElements)(JNIEnv*, jdoubleArray, jdouble*, jint);

    // 199-206: Get<Type>ArrayRegion
    void        (JNICALL *GetBooleanArrayRegion)(JNIEnv*, jbooleanArray, jsize, jsize, jboolean*);
    void        (JNICALL *GetByteArrayRegion)(JNIEnv*, jbyteArray, jsize, jsize, jbyte*);
    void        (JNICALL *GetCharArrayRegion)(JNIEnv*, jcharArray, jsize, jsize, jchar*);
    void        (JNICALL *GetShortArrayRegion)(JNIEnv*, jshortArray, jsize, jsize, jshort*);
    void        (JNICALL *GetIntArrayRegion)(JNIEnv*, jintArray, jsize, jsize, jint*);
    void        (JNICALL *GetLongArrayRegion)(JNIEnv*, jlongArray, jsize, jsize, jlong*);
    void        (JNICALL *GetFloatArrayRegion)(JNIEnv*, jfloatArray, jsize, jsize, jfloat*);
    void        (JNICALL *GetDoubleArrayRegion)(JNIEnv*, jdoubleArray, jsize, jsize, jdouble*);

    // 207-214: Set<Type>ArrayRegion
    void        (JNICALL *SetBooleanArrayRegion)(JNIEnv*, jbooleanArray, jsize, jsize, const jboolean*);
    void        (JNICALL *SetByteArrayRegion)(JNIEnv*, jbyteArray, jsize, jsize, const jbyte*);
    void        (JNICALL *SetCharArrayRegion)(JNIEnv*, jcharArray, jsize, jsize, const jchar*);
    void        (JNICALL *SetShortArrayRegion)(JNIEnv*, jshortArray, jsize, jsize, const jshort*);
    void        (JNICALL *SetIntArrayRegion)(JNIEnv*, jintArray, jsize, jsize, const jint*);
    void        (JNICALL *SetLongArrayRegion)(JNIEnv*, jlongArray, jsize, jsize, const jlong*);
    void        (JNICALL *SetFloatArrayRegion)(JNIEnv*, jfloatArray, jsize, jsize, const jfloat*);
    void        (JNICALL *SetDoubleArrayRegion)(JNIEnv*, jdoubleArray, jsize, jsize, const jdouble*);

    // 215-216: Natives
    jint        (JNICALL *RegisterNatives)(JNIEnv*, jclass, const void*, jint);
    jint        (JNICALL *UnregisterNatives)(JNIEnv*, jclass);

    // 217-218: Monitors
    jint        (JNICALL *MonitorEnter)(JNIEnv*, jobject);
    jint        (JNICALL *MonitorExit)(JNIEnv*, jobject);

    // 219
    jint        (JNICALL *GetJavaVM)(JNIEnv*, JavaVM**);

    // 220-221: String regions
    void        (JNICALL *GetStringRegion)(JNIEnv*, jstring, jsize, jsize, jchar*);
    void        (JNICALL *GetStringUTFRegion)(JNIEnv*, jstring, jsize, jsize, char*);

    // 222-223: Critical arrays
    void*       (JNICALL *GetPrimitiveArrayCritical)(JNIEnv*, jarray, jboolean*);
    void        (JNICALL *ReleasePrimitiveArrayCritical)(JNIEnv*, jarray, void*, jint);

    // 224-225: Critical strings
    const jchar*(JNICALL *GetStringCritical)(JNIEnv*, jstring, jboolean*);
    void        (JNICALL *ReleaseStringCritical)(JNIEnv*, jstring, const jchar*);

    // 226-227: Weak refs
    jweak       (JNICALL *NewWeakGlobalRef)(JNIEnv*, jobject);
    void        (JNICALL *DeleteWeakGlobalRef)(JNIEnv*, jweak);

    // 228
    jboolean    (JNICALL *ExceptionCheck)(JNIEnv*);

    // 229-231: NIO
    jobject     (JNICALL *NewDirectByteBuffer)(JNIEnv*, void*, jlong);
    void*       (JNICALL *GetDirectBufferAddress)(JNIEnv*, jobject);
    jlong       (JNICALL *GetDirectBufferCapacity)(JNIEnv*, jobject);

    // 232
    jobjectRefType (JNICALL *GetObjectRefType)(JNIEnv*, jobject);
};

// ---------------------------------------------------------------------------
// JNIEnv_ -- wraps JNINativeInterface_ with C++ convenience methods
// ---------------------------------------------------------------------------
struct JNIEnv_ {
    const JNINativeInterface_* functions;

    // Version
    jint GetVersion() {
        return functions->GetVersion(this);
    }

    // Class operations
    jclass FindClass(const char* name) {
        return functions->FindClass(this, name);
    }

    // Method IDs
    jmethodID GetMethodID(jclass cls, const char* name, const char* sig) {
        return functions->GetMethodID(this, cls, name, sig);
    }
    jmethodID GetStaticMethodID(jclass cls, const char* name, const char* sig) {
        return functions->GetStaticMethodID(this, cls, name, sig);
    }

    // Call instance methods (variadic)
    jobject CallObjectMethod(jobject obj, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jobject result = functions->CallObjectMethodV(this, obj, mid, args);
        va_end(args);
        return result;
    }
    jboolean CallBooleanMethod(jobject obj, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jboolean result = functions->CallBooleanMethodV(this, obj, mid, args);
        va_end(args);
        return result;
    }
    jint CallIntMethod(jobject obj, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jint result = functions->CallIntMethodV(this, obj, mid, args);
        va_end(args);
        return result;
    }
    jlong CallLongMethod(jobject obj, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jlong result = functions->CallLongMethodV(this, obj, mid, args);
        va_end(args);
        return result;
    }
    jfloat CallFloatMethod(jobject obj, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jfloat result = functions->CallFloatMethodV(this, obj, mid, args);
        va_end(args);
        return result;
    }
    jdouble CallDoubleMethod(jobject obj, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jdouble result = functions->CallDoubleMethodV(this, obj, mid, args);
        va_end(args);
        return result;
    }
    void CallVoidMethod(jobject obj, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        functions->CallVoidMethodV(this, obj, mid, args);
        va_end(args);
    }

    // Call static methods (variadic)
    jobject CallStaticObjectMethod(jclass cls, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jobject result = functions->CallStaticObjectMethodV(this, cls, mid, args);
        va_end(args);
        return result;
    }
    jboolean CallStaticBooleanMethod(jclass cls, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jboolean result = functions->CallStaticBooleanMethodV(this, cls, mid, args);
        va_end(args);
        return result;
    }
    jint CallStaticIntMethod(jclass cls, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jint result = functions->CallStaticIntMethodV(this, cls, mid, args);
        va_end(args);
        return result;
    }
    void CallStaticVoidMethod(jclass cls, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        functions->CallStaticVoidMethodV(this, cls, mid, args);
        va_end(args);
    }

    // Object operations
    jclass GetObjectClass(jobject obj) {
        return functions->GetObjectClass(this, obj);
    }
    jboolean IsInstanceOf(jobject obj, jclass cls) {
        return functions->IsInstanceOf(this, obj, cls);
    }
    jboolean IsSameObject(jobject ref1, jobject ref2) {
        return functions->IsSameObject(this, ref1, ref2);
    }

    // Local frame management
    jint PushLocalFrame(jint capacity) {
        return functions->PushLocalFrame(this, capacity);
    }
    jobject PopLocalFrame(jobject result) {
        return functions->PopLocalFrame(this, result);
    }
    jint EnsureLocalCapacity(jint capacity) {
        return functions->EnsureLocalCapacity(this, capacity);
    }

    // Object creation
    jobject NewObject(jclass cls, jmethodID mid, ...) {
        va_list args;
        va_start(args, mid);
        jobject result = functions->NewObjectV(this, cls, mid, args);
        va_end(args);
        return result;
    }

    // References
    jobject NewGlobalRef(jobject obj) {
        return functions->NewGlobalRef(this, obj);
    }
    void DeleteGlobalRef(jobject obj) {
        functions->DeleteGlobalRef(this, obj);
    }
    void DeleteLocalRef(jobject obj) {
        functions->DeleteLocalRef(this, obj);
    }

    // Strings
    jstring NewStringUTF(const char* str) {
        return functions->NewStringUTF(this, str);
    }
    const char* GetStringUTFChars(jstring str, jboolean* isCopy) {
        return functions->GetStringUTFChars(this, str, isCopy);
    }
    void ReleaseStringUTFChars(jstring str, const char* chars) {
        functions->ReleaseStringUTFChars(this, str, chars);
    }
    jsize GetStringUTFLength(jstring str) {
        return functions->GetStringUTFLength(this, str);
    }

    // Field IDs
    jfieldID GetFieldID(jclass cls, const char* name, const char* sig) {
        return functions->GetFieldID(this, cls, name, sig);
    }
    jfieldID GetStaticFieldID(jclass cls, const char* name, const char* sig) {
        return functions->GetStaticFieldID(this, cls, name, sig);
    }

    // Instance field getters
    jobject GetObjectField(jobject obj, jfieldID fid) {
        return functions->GetObjectField(this, obj, fid);
    }
    jint GetIntField(jobject obj, jfieldID fid) {
        return functions->GetIntField(this, obj, fid);
    }
    jlong GetLongField(jobject obj, jfieldID fid) {
        return functions->GetLongField(this, obj, fid);
    }
    jdouble GetDoubleField(jobject obj, jfieldID fid) {
        return functions->GetDoubleField(this, obj, fid);
    }
    jfloat GetFloatField(jobject obj, jfieldID fid) {
        return functions->GetFloatField(this, obj, fid);
    }
    jboolean GetBooleanField(jobject obj, jfieldID fid) {
        return functions->GetBooleanField(this, obj, fid);
    }

    // Static field getters
    jobject GetStaticObjectField(jclass cls, jfieldID fid) {
        return functions->GetStaticObjectField(this, cls, fid);
    }
    jint GetStaticIntField(jclass cls, jfieldID fid) {
        return functions->GetStaticIntField(this, cls, fid);
    }
    jboolean GetStaticBooleanField(jclass cls, jfieldID fid) {
        return functions->GetStaticBooleanField(this, cls, fid);
    }

    // Instance field setters
    void SetObjectField(jobject obj, jfieldID fid, jobject val) {
        functions->SetObjectField(this, obj, fid, val);
    }
    void SetBooleanField(jobject obj, jfieldID fid, jboolean val) {
        functions->SetBooleanField(this, obj, fid, val);
    }
    void SetIntField(jobject obj, jfieldID fid, jint val) {
        functions->SetIntField(this, obj, fid, val);
    }
    void SetFloatField(jobject obj, jfieldID fid, jfloat val) {
        functions->SetFloatField(this, obj, fid, val);
    }
    void SetDoubleField(jobject obj, jfieldID fid, jdouble val) {
        functions->SetDoubleField(this, obj, fid, val);
    }

    // Exceptions
    jboolean ExceptionCheck() {
        return functions->ExceptionCheck(this);
    }
    void ExceptionClear() {
        functions->ExceptionClear(this);
    }

    // Arrays
    jsize GetArrayLength(jarray arr) {
        return functions->GetArrayLength(this, arr);
    }
    jobject GetObjectArrayElement(jobjectArray arr, jsize index) {
        return functions->GetObjectArrayElement(this, arr, index);
    }
};

// ---------------------------------------------------------------------------
// JNIInvokeInterface_ -- JavaVM function table
// ---------------------------------------------------------------------------
struct JNIInvokeInterface_ {
    void* reserved0;
    void* reserved1;
    void* reserved2;

    jint (JNICALL *DestroyJavaVM)(JavaVM*);
    jint (JNICALL *AttachCurrentThread)(JavaVM*, void**, void*);
    jint (JNICALL *DetachCurrentThread)(JavaVM*);
    jint (JNICALL *GetEnv)(JavaVM*, void**, jint);
    jint (JNICALL *AttachCurrentThreadAsDaemon)(JavaVM*, void**, void*);
};

// ---------------------------------------------------------------------------
// JavaVM_ -- wraps JNIInvokeInterface_ with C++ convenience methods
// ---------------------------------------------------------------------------
struct JavaVM_ {
    const JNIInvokeInterface_* functions;

    jint AttachCurrentThread(JNIEnv** env, void* args = nullptr) {
        return functions->AttachCurrentThread(this, (void**)env, args);
    }
    jint DetachCurrentThread() {
        return functions->DetachCurrentThread(this);
    }
    jint GetEnv(JNIEnv** env, jint version = JNI_VERSION_1_8) {
        return functions->GetEnv(this, (void**)env, version);
    }
    jint DestroyJavaVM() {
        return functions->DestroyJavaVM(this);
    }
};

// ---------------------------------------------------------------------------
// Function pointer type for JNI_GetCreatedJavaVMs
// ---------------------------------------------------------------------------
typedef jint(JNICALL* JNI_GetCreatedJavaVMs_t)(JavaVM**, jsize, jsize*);
