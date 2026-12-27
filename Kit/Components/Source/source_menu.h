/* This menu only narrows the routing policy. Choosing an app never starts it,
   redirects its output, or gives us access to any new device. */
#pragma once
#include "app_choice.h"
static SourceChoice menuChoice;
static SourceChoice read_choice(void){
    int dir=source_directory();
    SourceChoice choice=source_choice_at(dir);
    if(dir>=0)close(dir);
    return choice;
}
static void source_submenu(Obj menu){
    Obj choices=group(menu,"Source App");
    menuChoice=read_choice();
    if(menuChoice.mode==HR_BLOCK){
        menuItem(choices,"Check source preference…",PINAPP);
        return;
    }
    NUM(menuItem(choices,"Automatic",AUTOAPP),"setState:",menuChoice.mode==HR_AUTO);
    if(menuChoice.mode==HR_PIN){
        Obj ws=N(cls("NSWorkspace"),"sharedWorkspace");
        Obj url=O(ws,"URLForApplicationWithBundleIdentifier:",str(menuChoice.id));
        Obj title=url?N(N(url,"lastPathComponent"),"stringByDeletingPathExtension"):NULL;
        Obj pinned=menuItem(choices,"",0);
        SET(pinned,"setTitle:",O(str("Only "),"stringByAppendingString:",title?title:str(menuChoice.id)));
        NUM(pinned,"setState:",1);
    }
    divide(choices);
    menuItem(choices,"Limit to One App…",PINAPP);
}
static bool app_identifier(Obj url,char out[HR_ID_SIZE]){
    if(!url||!FN(signed char)(url,sel("isFileURL"))||
       !FN(signed char,Obj)(N(url,"pathExtension"),sel("isEqualToString:"),str("app")))return false;
    /* Read metadata only. Never load the selected executable. */
    Obj bundle=O(cls("NSBundle"),"bundleWithURL:",url);
    Obj info=N(bundle,"infoDictionary");
    Obj package=O(info,"objectForKey:",str("CFBundlePackageType"));
    Obj identity=O(info,"objectForKey:",str("CFBundleIdentifier"));
    if(!FN(signed char,Obj)(package,sel("isKindOfClass:"),cls("NSString"))||
       !FN(signed char,Obj)(package,sel("isEqualToString:"),str("APPL"))||
       !FN(signed char,Obj)(identity,sel("isKindOfClass:"),cls("NSString"))||
       !N(bundle,"executableURL"))return false;
    const char *id=FN(const char*)(identity,sel("UTF8String"));
    if(!source_id_valid(id)||(size_t)FN(I)(identity,sel("length"))!=strlen(id))return false;
    strlcpy(out,id,HR_ID_SIZE);
    return true;
}
static void choose_source(bool automatic){
    if(state!=READY&&state!=STOPPED)return;
    if(menuChoice.mode==HR_BLOCK){
        dialog("Check the source preference","The source-app file in Library/Application Support/Headphone Relay Universal could not be verified. Relay will wait until it is repaired or removed.",NULL);
        return;
    }
    if(present(RELAY "auto-recording")||present(RELAY "recording-mode")){
        dialog("Recording in progress","Finish recording before changing the source app.",NULL);return;
    }
    char id[HR_ID_SIZE]={0};
    if(!automatic){
        static void *types;
        if(!types)types=dlopen("/System/Library/Frameworks/UniformTypeIdentifiers.framework/UniformTypeIdentifiers",RTLD_LAZY|RTLD_LOCAL);
        Obj type=types?O(cls("UTType"),"typeWithIdentifier:",str("com.apple.application-bundle")):NULL;
        if(!type){dialog("Couldn’t open the app picker","No settings were changed.",NULL);return;}
        Obj picker=N(cls("NSOpenPanel"),"openPanel");
        SET(picker,"setAllowedContentTypes:",O(cls("NSArray"),"arrayWithObject:",type));
        BOOL(picker,"setAllowsMultipleSelection:",0);
        BOOL(picker,"setCanChooseDirectories:",0);
        BOOL(picker,"setCanChooseFiles:",1);
        SET(picker,"setDirectoryURL:",O(cls("NSURL"),"fileURLWithPath:",str("/Applications")));
        SET(picker,"setMessage:",str("Allow only this app through Headphone Relay. Select Headphone Relay in the app’s audio settings. Other Mac audio stays on its usual output."));
        SET(picker,"setPrompt:",str("Use Only This App"));
        if(FN(I)(picker,sel("runModal"))!=1)return;
        if(!app_identifier(N(picker,"URL"),id)){
            dialog("Choose an installed audio app","The selected app needs a valid Mac app identifier. Relay and system audio helpers are excluded.",NULL);
            return;
        }
    }else if(menuChoice.mode==HR_AUTO)return;
    else if(!dialog("Follow the app using Headphone Relay?","Any one identifiable app using the dedicated output can play through the relay. The Mac sound output stays unchanged.","Use Automatic"))return;
    int dir=source_directory();
    bool ok=source_change_at(dir,menuChoice,automatic?NULL:id);
    if(dir>=0)close(dir);
    if(!ok)dialog("Couldn’t change the source","Check the current preference and try again. No device was changed.",NULL);
}
