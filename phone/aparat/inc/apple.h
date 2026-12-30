/* The few declarations of the system's libraries this code needs: built without Apple's SDK. Constants and layouts are the public ABI. */
#ifndef APPLE_H
#define APPLE_H
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <limits.h>
#define __unused __attribute__((unused))
#define __printflike(a, b) __attribute__((format(printf, a, b)))
typedef long ssize_t; typedef unsigned char Boolean; typedef int32_t OSStatus; typedef uint32_t FourCharCode, OSType; typedef uint16_t mode_t;
#define noErr 0
/* C library */
int printf(const char *, ...); int snprintf(char *, size_t, const char *, ...); int vsnprintf(char *, size_t, const char *, va_list);
void *malloc(size_t); void *calloc(size_t, size_t); void *realloc(void *, size_t); void free(void *); void *memcpy(void *, const void *, size_t); void *memset(void *, int, size_t); int memcmp(const void *, const void *, size_t);
size_t strlen(const char *); int strcmp(const char *, const char *); int strncmp(const char *, const char *, size_t); char *strstr(const char *, const char *); char *strerror(int); int tolower(int); void qsort(void *, size_t, size_t, int (*)(const void *, const void *)); int abs(int);
int open(const char *, int, ...); int close(int); ssize_t read(int, void *, size_t); ssize_t write(int, const void *, size_t); int access(const char *, int); int usleep(unsigned); int ioctl(int, unsigned long, ...); int fcntl(int, int, ...); long lseek(int, long, int);
int shm_open(const char *, int, ...); void *mmap(void *, size_t, int, int, int, long); int munmap(void *, size_t); int getpid(void); const char *getprogname(void); int sysctlbyname(const char *, void *, size_t *, void *, size_t);
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_NONBLOCK 4
#define O_APPEND 8
#define O_CREAT 0x200
#define O_NOCTTY 0x20000
#define F_OK 0
#define SEEK_SET 0
#define SEEK_END 2
extern int *__error(void);
#define errno (*__error())
#define EIO 5
#define EBUSY 16
#define EAGAIN 35
#define ENOTSUP 45
#define ENODEV 19
#define ETIMEDOUT 60
double fabs(double), fmax(double, double), fmin(double, double), sqrt(double), log2(double), log10(double), log(double), exp(double), pow(double, double), floor(double), ceil(double), round(double); long long llround(double); long lroundf(float); long lround(double);
float fabsf(float), sqrtf(float), logf(float), log2f(float), powf(float, float), expf(float), floorf(float), ceilf(float), roundf(float), fminf(float, float), fmaxf(float, float), exp2f(float), tanhf(float); double exp2(double);
#define isfinite(x) __builtin_isfinite(x)
#define isnan(x) __builtin_isnan(x)
#define INFINITY __builtin_inff()
#define NAN __builtin_nanf("")
#define M_PI 3.14159265358979323846
typedef struct _pthread *pthread_t; typedef struct { long sig; char o[56]; } pthread_mutex_t;
#define PTHREAD_MUTEX_INITIALIZER { 0x32AAABA7, { 0 } }
int pthread_mutex_init(pthread_mutex_t *, const void *); int pthread_mutex_lock(pthread_mutex_t *); int pthread_mutex_unlock(pthread_mutex_t *); int pthread_create(pthread_t *, const void *, void *(*)(void *), void *); int pthread_join(pthread_t, void **); int pthread_setname_np(const char *); int pthread_set_qos_class_self_np(unsigned, int);
#define RTLD_DEFAULT ((void *)-2)
#define RTLD_NOW 2
#define RTLD_LOCAL 4
#define RTLD_GLOBAL 8
void *dlsym(void *, const char *); void *dlopen(const char *, int);
struct mach_header; void _dyld_register_func_for_add_image(void (*)(const struct mach_header *, intptr_t));
uint64_t mach_absolute_time(void); typedef struct { uint32_t numer, denom; } mach_timebase_info_data_t; int mach_timebase_info(mach_timebase_info_data_t *);
typedef struct dq *dispatch_queue_t; dispatch_queue_t dispatch_get_global_queue(long, unsigned long); void dispatch_apply_f(size_t, dispatch_queue_t, void *, void (*)(void *, size_t));
#define QOS_CLASS_USER_INTERACTIVE 0x21
/* Objective-C runtime */
typedef struct objc_class *Class; typedef struct objc_object *id; typedef struct objc_selector *SEL; typedef void (*IMP)(void); typedef struct objc_method *Method; typedef struct objc_ivar *Ivar; typedef bool BOOL;
#define YES 1
#define NO 0
#define nil ((id)0)
#define Nil ((Class)0)
#define OBJC_ASSOCIATION_RETAIN_NONATOMIC 1
void objc_msgSend(void); Class objc_getClass(const char *); SEL sel_registerName(const char *); const char *sel_getName(SEL); Class object_getClass(id); const char *object_getClassName(id); const char *class_getName(Class); Class class_getSuperclass(Class);
Method class_getInstanceMethod(Class, SEL); Method class_getClassMethod(Class, SEL); Method *class_copyMethodList(Class, unsigned *); Ivar *class_copyIvarList(Class, unsigned *); BOOL class_addMethod(Class, SEL, IMP, const char *); IMP class_replaceMethod(Class, SEL, IMP, const char *); BOOL class_respondsToSelector(Class, SEL);
IMP method_getImplementation(Method); IMP method_setImplementation(Method, IMP); const char *method_getTypeEncoding(Method); SEL method_getName(Method); const char *ivar_getName(Ivar); const char *ivar_getTypeEncoding(Ivar); ptrdiff_t ivar_getOffset(Ivar); Ivar class_getInstanceVariable(Class, const char *);
void *objc_autoreleasePoolPush(void); void objc_autoreleasePoolPop(void *);
/* CoreFoundation */
typedef const void *CFTypeRef; typedef long CFIndex; typedef unsigned long CFTypeID; typedef const struct cfs *CFStringRef; typedef const struct cfd *CFDictionaryRef; typedef struct cfd *CFMutableDictionaryRef; typedef const struct cfa *CFArrayRef; typedef const struct cfn *CFNumberRef; typedef const struct cfb *CFBooleanRef; typedef struct cfset *CFMutableSetRef; typedef const struct cfal *CFAllocatorRef;
#define CFSTR(x) ((CFStringRef)__builtin___CFStringMakeConstantString(x))
#define kCFStringEncodingUTF8 0x08000100u
enum { kCFNumberSInt32Type = 3, kCFNumberSInt64Type = 4, kCFNumberFloat64Type = 6, kCFNumberIntType = 9, kCFNumberFloatType = 12, kCFNumberDoubleType = 13 };
extern const CFBooleanRef kCFBooleanTrue, kCFBooleanFalse; extern const char kCFTypeArrayCallBacks[], kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[], kCFTypeSetCallBacks[];
CFTypeRef CFRetain(CFTypeRef); void CFRelease(CFTypeRef); CFTypeID CFGetTypeID(CFTypeRef); Boolean CFEqual(CFTypeRef, CFTypeRef); CFStringRef CFCopyDescription(CFTypeRef);
CFTypeID CFStringGetTypeID(void), CFArrayGetTypeID(void), CFDictionaryGetTypeID(void), CFNumberGetTypeID(void), CFBooleanGetTypeID(void); Boolean CFBooleanGetValue(CFTypeRef);
CFStringRef CFStringCreateWithCString(CFAllocatorRef, const char *, uint32_t); CFStringRef CFStringCreateWithFormat(CFAllocatorRef, CFDictionaryRef, CFStringRef, ...); Boolean CFStringGetCString(CFStringRef, char *, CFIndex, uint32_t);
CFArrayRef CFArrayCreate(CFAllocatorRef, const void **, CFIndex, const void *); CFIndex CFArrayGetCount(CFArrayRef); const void *CFArrayGetValueAtIndex(CFArrayRef, CFIndex); CFNumberRef CFNumberCreate(CFAllocatorRef, CFIndex, const void *); Boolean CFNumberGetValue(CFNumberRef, CFIndex, void *);
CFDictionaryRef CFDictionaryCreate(CFAllocatorRef, const void **, const void **, CFIndex, const void *, const void *); CFMutableDictionaryRef CFDictionaryCreateMutable(CFAllocatorRef, CFIndex, const void *, const void *); CFMutableDictionaryRef CFDictionaryCreateMutableCopy(CFAllocatorRef, CFIndex, CFDictionaryRef);
CFIndex CFDictionaryGetCount(CFDictionaryRef); const void *CFDictionaryGetValue(CFDictionaryRef, const void *); void CFDictionarySetValue(CFMutableDictionaryRef, const void *, const void *); void CFDictionaryGetKeysAndValues(CFDictionaryRef, const void **, const void **); Boolean CFDictionaryContainsKey(CFDictionaryRef, const void *); void CFDictionaryApplyFunction(CFDictionaryRef, void (*)(const void *, const void *, void *), void *);
CFMutableSetRef CFSetCreateMutable(CFAllocatorRef, CFIndex, const void *); Boolean CFSetContainsValue(CFMutableSetRef, const void *); void CFSetAddValue(CFMutableSetRef, const void *);
/* CoreMedia, CoreVideo, IOSurface */
typedef struct { int64_t value; int32_t timescale; uint32_t flags; int64_t epoch; } CMTime; typedef struct opaqueCMSampleBuffer *CMSampleBufferRef; typedef const struct cmf *CMVideoFormatDescriptionRef; typedef struct cmc *CMClockRef;
typedef struct OpaqueCMBaseObject *CMBaseObjectRef; typedef const void *CMBaseClassID;
extern const CMTime kCMTimeInvalid;
#define CMTIME_IS_VALID(t) (((t).flags & 1) != 0)
#define kCMAttachmentMode_ShouldPropagate 1
CMTime CMTimeMake(int64_t, int32_t); CMTime CMTimeSubtract(CMTime, CMTime); int32_t CMTimeCompare(CMTime, CMTime); double CMTimeGetSeconds(CMTime); CFDictionaryRef CMTimeCopyAsDictionary(CMTime, CFAllocatorRef); CMClockRef CMClockGetHostTimeClock(void); CMTime CMClockMakeHostTimeFromSystemUnits(uint64_t);
OSStatus CMVideoFormatDescriptionCreate(CFAllocatorRef, FourCharCode, int32_t, int32_t, CFDictionaryRef, CMVideoFormatDescriptionRef *); CFTypeRef CMGetAttachment(CFTypeRef, CFStringRef, uint32_t *); void CMSetAttachment(CFTypeRef, CFStringRef, CFTypeRef, uint32_t);
typedef struct __CVBuffer *CVPixelBufferRef, *CVImageBufferRef, *CVBufferRef; typedef struct cvpool *CVPixelBufferPoolRef; typedef int32_t CVReturn; typedef struct __IOSurface *IOSurfaceRef; typedef uint32_t IOSurfaceID;
#define kCVReturnSuccess 0
#define kCVReturnWouldExceedAllocationThreshold (-6689)
#define kCVAttachmentMode_ShouldPropagate 1
extern const CFStringRef kCVImageBufferColorPrimariesKey, kCVImageBufferColorPrimaries_ITU_R_709_2, kCVImageBufferTransferFunctionKey, kCVImageBufferTransferFunction_ITU_R_709_2, kCVImageBufferYCbCrMatrixKey, kCVImageBufferYCbCrMatrix_ITU_R_601_4, kCVPixelBufferPoolAllocationThresholdKey, kCVPixelBufferPoolMinimumBufferCountKey;
CVImageBufferRef CMSampleBufferGetImageBuffer(CMSampleBufferRef);
CFTypeRef CVBufferCopyAttachment(CVBufferRef, CFStringRef, uint32_t *); void CVBufferSetAttachment(CVBufferRef, CFStringRef, CFTypeRef, uint32_t); void CVBufferRemoveAttachment(CVBufferRef, CFStringRef);
void CVPixelBufferRelease(CVPixelBufferRef); CVReturn CVPixelBufferLockBaseAddress(CVPixelBufferRef, uint64_t); CVReturn CVPixelBufferUnlockBaseAddress(CVPixelBufferRef, uint64_t); void *CVPixelBufferGetBaseAddress(CVPixelBufferRef); void *CVPixelBufferGetBaseAddressOfPlane(CVPixelBufferRef, size_t);
size_t CVPixelBufferGetBytesPerRow(CVPixelBufferRef), CVPixelBufferGetBytesPerRowOfPlane(CVPixelBufferRef, size_t), CVPixelBufferGetHeightOfPlane(CVPixelBufferRef, size_t), CVPixelBufferGetWidth(CVPixelBufferRef), CVPixelBufferGetHeight(CVPixelBufferRef), CVPixelBufferGetDataSize(CVPixelBufferRef); OSType CVPixelBufferGetPixelFormatType(CVPixelBufferRef);
void CVPixelBufferGetExtendedPixels(CVPixelBufferRef, size_t *, size_t *, size_t *, size_t *); CVReturn CVPixelBufferFillExtendedPixels(CVPixelBufferRef); IOSurfaceRef CVPixelBufferGetIOSurface(CVPixelBufferRef);
CFTypeID CVPixelBufferPoolGetTypeID(void); CVReturn CVPixelBufferPoolCreatePixelBufferWithAuxAttributes(CFAllocatorRef, CVPixelBufferPoolRef, CFDictionaryRef, CVPixelBufferRef *); void CVPixelBufferPoolFlush(CVPixelBufferPoolRef, uint64_t); CFDictionaryRef CVPixelBufferPoolGetAttributes(CVPixelBufferPoolRef);
IOSurfaceID IOSurfaceGetID(IOSurfaceRef); size_t IOSurfaceGetAllocSize(IOSurfaceRef);
/* struct stat, arm64: 144 bytes, the size at 96 */
struct stat { char a[96]; int64_t st_size; char b[40]; };
_Static_assert(sizeof(struct stat) == 144 && offsetof(struct stat, st_size) == 96, "stat");
int fstat(int, struct stat *);
size_t strlcpy(char *, const char *, size_t);
Class objc_allocateClassPair(Class, const char *, size_t); void objc_registerClassPair(Class); id class_createInstance(Class, size_t); void object_setIvarWithStrongDefault(id, Ivar, id);
typedef struct { CFIndex location, length; } CFRange; CFRange CFStringFind(CFStringRef, CFStringRef, unsigned long);
#define kCFNotFound (-1L)
#endif
