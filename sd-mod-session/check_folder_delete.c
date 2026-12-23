#define _GNU_SOURCE
#include <assert.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include "src/browser_folder_delete.inc"
static void make(const char*p){assert(!mkdir(p,0700));}
static void file(const char*p){FILE*f=fopen(p,"wb");assert(f&&fwrite("keep",1,4,f)==4&&!fclose(f));}
int main(void){
 char tmp[]="/tmp/folder-delete-check-XXXXXX";assert(mkdtemp(tmp));
 char card[PATH_MAX],folder[PATH_MAX],child[PATH_MAX],nested[PATH_MAX],outside[PATH_MAX],keep[PATH_MAX],linkname[PATH_MAX];
 snprintf(card,sizeof card,"%s/card",tmp);make(card);snprintf(folder,sizeof folder,"%s/card/Kit",tmp);make(folder);
 snprintf(nested,sizeof nested,"%s/card/Kit/Nested",tmp);make(nested);snprintf(child,sizeof child,"%s/card/Kit/Nested/Audio.wav",tmp);file(child);
 snprintf(outside,sizeof outside,"%s/outside",tmp);make(outside);snprintf(keep,sizeof keep,"%s/outside/Keep.wav",tmp);file(keep);
 snprintf(linkname,sizeof linkname,"%s/card/Kit/link",tmp);assert(!symlink(outside,linkname));
 struct folder_delete_target t;assert(folder_delete_prepare(&t,card,folder)&&!access(child,F_OK));
 assert(!folder_delete_prepare(&t,card,card));assert(folder_delete_prepare(&t,card,folder));
 assert(folder_delete_confirmed(&t)&&access(folder,F_OK)&&!access(keep,F_OK));
 // A later directory at the same path was never confirmed.
 make(folder);snprintf(child,sizeof child,"%s/card/Kit/Old.wav",tmp);file(child);assert(folder_delete_prepare(&t,card,folder));
 snprintf(nested,sizeof nested,"%s/card/OldKit",tmp);assert(!rename(folder,nested));make(folder);assert(!folder_delete_confirmed(&t)&&!access(folder,F_OK));
 // Ancestor symlink swaps cannot redirect deletion to another directory.
 assert(folder_delete_prepare(&t,card,nested));snprintf(linkname,sizeof linkname,"%s/card/Linked",tmp);assert(!symlink(nested,linkname));assert(!folder_delete_prepare(&t,card,linkname));assert(!unlink(linkname));
 // Preflight refuses unsupported entries before deleting regular files.
 char fifo[PATH_MAX];snprintf(fifo,sizeof fifo,"%s/card/OldKit/pipe",tmp);assert(!mkfifo(fifo,0600));assert(folder_delete_prepare(&t,card,nested));assert(!folder_delete_confirmed(&t));
 snprintf(child,sizeof child,"%s/card/OldKit/Old.wav",tmp);assert(!access(child,F_OK));assert(!unlink(fifo));assert(folder_delete_confirmed(&t));
 assert(!rmdir(folder));assert(!rmdir(card));assert(!unlink(keep)&&!rmdir(outside)&&!rmdir(tmp));
 puts("PASS folder deletion: read-only prepare, recursive Confirm, symlink contents never followed, root/linked selection refused, replaced target refused, preflight preserves files on unsupported tree");
}
