// Starts the game on the external display when there is one, at that display's size.
#import <AppKit/AppKit.h>
#include <limits.h>
#include <mach-o/dyld.h>
int main(int argc,char**argv){ @autoreleasepool {
  char p[PATH_MAX],r[PATH_MAX],g[PATH_MAX+32],h[PATH_MAX]; uint32_t n=sizeof p;
  if(_NSGetExecutablePath(p,&n)||!realpath(p,r)||!getenv("HOME"))return 1;
  *strrchr(r,'/')=0; snprintf(g,sizeof g,"%s/ja_enhanced.arm64",r);
  snprintf(h,sizeof h,"%s/Library/Application Support/JAEnhanced-Rend2",getenv("HOME"));

  // same numbering as SDL: main display first, the rest in system order, no mirrors
  CGDirectDisplayID ids[16],pick=CGMainDisplayID(); uint32_t cnt=0; int index=0,i2=0;
  CGGetOnlineDisplayList(16,ids,&cnt);
  for(uint32_t i=0;i<cnt;i++){
    if(ids[i]==CGMainDisplayID()||CGDisplayMirrorsDisplay(ids[i])!=kCGNullDirectDisplay)continue;
    i2++;
    if(CGDisplayIsBuiltin(pick)&&!CGDisplayIsBuiltin(ids[i])){pick=ids[i];index=i2;}
  }
  char d[16]="0",w[16]="",t[16]="";
  snprintf(d,sizeof d,"%d",index);
  for(NSScreen*s in NSScreen.screens)
    if([s.deviceDescription[@"NSScreenNumber"] unsignedIntValue]==pick){
      double top=0; if(@available(macOS 12.0,*))top=s.safeAreaInsets.top; // notch
      int W=s.frame.size.width,H=s.frame.size.height-top;
      snprintf(w,sizeof w,"%d",W&~1); snprintf(t,sizeof t,"%d",H&~1);
    }
  char**a=calloc(argc+24,sizeof*a); int k=0; a[k++]=g;
#define SET(c,v) a[k++]="+set";a[k++]=c;a[k++]=v;
  SET("fs_homepath",h) SET("fs_basepath",h) SET("r_display",d)
  if(*w){ SET("r_mode","-1") SET("r_customwidth",w) SET("r_customheight",t) }
  for(int i=1;i<argc;i++)a[k++]=argv[i];
  if(getenv("LAUNCH_DRY")){for(int i=0;i<k;i++)puts(a[i]);return 0;}
  execv(g,a); perror("execv"); return 1; } }
