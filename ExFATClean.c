#include <CoreServices/CoreServices.h>
#include <DiskArbitration/DiskArbitration.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>

// Take a snapshot of mounted external media. Rebuild the event stream when
// a physical drive is attached, removed, or mounted under another name.
typedef struct { char path[PATH_MAX]; fsid_t fsid; } Volume;
static Volume *volumes;
static int volume_count;
static DASessionRef session;
static const int directory = O_RDONLY | O_DIRECTORY | O_NOFOLLOW;

static int discover(Volume **result) {
    struct statfs *mounts;
    int count=getmntinfo(&mounts,MNT_NOWAIT);
    if (!count) return -1;
    Volume *list=calloc(count,sizeof *list);
    if (!list) return -1;
    int used=0;
    for (int i=0;i<count;i++) {
        struct statfs *fs=&mounts[i];
        if (strcmp(fs->f_fstypename,"exfat") || (fs->f_flags & MNT_RDONLY) ||
            strncmp(fs->f_mntfromname,"/dev/",5)) continue;
        DADiskRef disk=DADiskCreateFromBSDName(NULL,session,fs->f_mntfromname+5);
        if (!disk) continue;
        CFDictionaryRef info=DADiskCopyDescription(disk);
        CFRelease(disk);
        if (!info) continue;
        CFTypeRef internal=CFDictionaryGetValue(info,kDADiskDescriptionDeviceInternalKey);
        CFTypeRef protocol=CFDictionaryGetValue(info,kDADiskDescriptionDeviceProtocolKey);
        if (internal && CFEqual(internal,kCFBooleanFalse) && protocol &&
            !CFEqual(protocol,CFSTR("Disk Image")) && !CFEqual(protocol,CFSTR("Virtual Interface"))) {
            strlcpy(list[used].path,fs->f_mntonname,sizeof list[used].path);
            list[used++].fsid=fs->f_fsid;
        }
        CFRelease(info);
    }
    *result=list;
    return used;
}

static int root(int i) {
    int fd=open(volumes[i].path,directory);
    if (fd<0) return -1;
    struct statfs fs;
    if (!fstatfs(fd,&fs) && !memcmp(&fs.f_fsid,&volumes[i].fsid,sizeof fs.f_fsid)
        && !strcmp(fs.f_fstypename,"exfat")) return fd;
    close(fd);
    return -1;
}

static void scan(int fd, int recursive, dev_t device) {
    DIR *dir=fdopendir(fd);
    if (!dir) { close(fd); return; }
    struct dirent *e;
    while ((e=readdir(dir))) {
        const char *n=e->d_name;
        if (!strcmp(n,".") || !strcmp(n,"..")) continue;
        if (recursive && e->d_type==DT_DIR) {
            int child=openat(fd,n,directory);
            if (child<0) continue;
            struct stat st;
            if (!fstat(child,&st) && st.st_dev==device) scan(child,1,device);
            else close(child);
        } else if (e->d_type==DT_REG && !strncmp(n,"._",2)) {
            int file=openat(fd,n,O_RDONLY|O_NOFOLLOW|O_NONBLOCK);
            if (file<0) continue;
            unsigned char header[4];
            struct stat old,now;
            if (read(file,header,4)==4 && !memcmp(header,"\0\5\26\7",4) &&
                !fstat(file,&old) && !fstatat(fd,n,&now,AT_SYMLINK_NOFOLLOW) &&
                now.st_dev==device && old.st_ino==now.st_ino &&
                unlinkat(fd,n,0)<0 && errno!=ENOENT) perror("remove AppleDouble");
            close(file);
        }
    }
    closedir(dir);
}

static void clean(int i, const char *relative, int deep) {
    int fd=root(i);
    if (fd<0) return;
    struct stat st;
    if (fstat(fd,&st)) {close(fd);return;}
    dev_t device=st.st_dev;
    char path[PATH_MAX];
    if (strlcpy(path,relative,sizeof path)>=sizeof path) {close(fd);return;}
    char *part,*rest=path;
    while ((part=strsep(&rest,"/"))) {
        if (!*part) continue;
        if (!strcmp(part,"..")) {close(fd);return;}
        int next=openat(fd,part,directory);
        close(fd); fd=next;
        if (fd<0) return;
        if (fstat(fd,&st) || st.st_dev!=device) {close(fd);return;}
    }
    scan(fd,deep,device);
}

static void changes(ConstFSEventStreamRef s,void *ctx,size_t count,void *paths,
                    const FSEventStreamEventFlags flags[],const FSEventStreamEventId events[]) {
    for (size_t j=0;j<count;j++) {
        const char *p=((char **)paths)[j];
        for (int i=0;i<volume_count;i++) {
            size_t n=strlen(volumes[i].path);
            if (!strncmp(p,volumes[i].path,n) && (!p[n] || p[n]=='/'))
                clean(i,p+n,flags[j] & (kFSEventStreamEventFlagMustScanSubDirs|kFSEventStreamEventFlagMount));
            else if (!strcmp(p,"/Volumes") && (flags[j]&kFSEventStreamEventFlagMustScanSubDirs))
                clean(i,"",1);
        }
    }
}

static void *initial_scan(void *unused) {
    for (int i=0;i<volume_count;i++) clean(i,"",1);
    return NULL;
}

static void check_mounts(CFRunLoopTimerRef timer, void *unused) {
    Volume *next=NULL;
    int count=discover(&next);
    if (count<0) return;
    int changed=count!=volume_count || (count && memcmp(next,volumes,count*sizeof *next));
    free(next);
    if (changed) exit(0); // launchd starts a fresh scan and watcher
}

int main(void) {
    session=DASessionCreate(NULL);
    if (!session || (volume_count=discover(&volumes))<0) return 1;
    CFMutableArrayRef paths=CFArrayCreateMutable(NULL,0,&kCFTypeArrayCallBacks);
    CFArrayAppendValue(paths,CFSTR("/Volumes"));
    for (int i=0;i<volume_count;i++) {
        CFStringRef path=CFStringCreateWithFileSystemRepresentation(NULL,volumes[i].path);
        if (!path) return 1;
        CFArrayAppendValue(paths,path);
        CFRelease(path);
    }
    FSEventStreamRef stream=FSEventStreamCreate(NULL,changes,NULL,paths,kFSEventStreamEventIdSinceNow,2,0);
    if (!stream) return 1;
    FSEventStreamScheduleWithRunLoop(stream,CFRunLoopGetCurrent(),kCFRunLoopDefaultMode);
    if (!FSEventStreamStart(stream)) return 1;
    pthread_t worker;
    if (pthread_create(&worker,NULL,initial_scan,NULL)) return 1;
    pthread_detach(worker);
    CFRunLoopTimerRef timer=CFRunLoopTimerCreate(NULL,CFAbsoluteTimeGetCurrent()+3,3,0,0,check_mounts,NULL);
    CFRunLoopAddTimer(CFRunLoopGetCurrent(),timer,kCFRunLoopDefaultMode);
    CFRunLoopRun();
    return 0;
}
