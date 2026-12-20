#include "TKGPUCoreInternal.H"
#include "TKGPUList.H"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "TKGPUUtf8.H"

/* Tcl 8.6 indexes UTF-16 units even when the host supplies standard UTF-8. */
static int string_length(tg_interp *i,const char *text) {
    size_t left=strlen(text),count=0,used;
    const unsigned char *p=(const unsigned char *)text;
    while(left) {
        uint32_t cp;
        if(tg_utf8_decode(p,left,&cp,&used)!=TG_OK)
            return tg_set_result(i,"invalid UTF-8",TG_ERROR);
        count+=cp>0xffff?2:1;
        p+=used; left-=used;
    }
    char result[32];
    snprintf(result,sizeof result,"%zu",count);
    return tg_set_result_kind(i,result,TG_RESULT_INTEGER);
}

/* Parse the entire level before returning. Later duplicate keys win. */
static int dict_lookup(tg_interp *i,size_t n,char **a,int exists) {
    char key[MAX_WORD],value[MAX_WORD],selected[MAX_WORD],msg[MAX_WORD+64];
    const char *level=a[2];
    for(size_t depth=3;depth<n;depth++) {
        const char *p=level;
        int found=0,rc;
        char next[MAX_WORD];
        while((rc=tg_list_next(&p,key,sizeof key))>0) {
            rc=tg_list_next(&p,value,sizeof value);
            if(rc<=0&&exists) return tg_set_result_kind(i,"0",TG_RESULT_BOOLEAN);
            if(rc==0) return tg_set_result(i,"missing value to go with key",TG_ERROR);
            if(rc<0) break;
            if(!strcmp(key,a[depth])) { strcpy(next,value); found=1; }
        }
        if(rc<0&&exists) return tg_set_result_kind(i,"0",TG_RESULT_BOOLEAN);
        if(rc<0) return tg_set_result(i,"invalid or unsupported list",TG_ERROR);
        if(!found) {
            if(exists) return tg_set_result_kind(i,"0",TG_RESULT_BOOLEAN);
            snprintf(msg,sizeof msg,"key \"%s\" not known in dictionary",a[depth]);
            return tg_set_result(i,msg,TG_ERROR);
        }
        strcpy(selected,next);
        level=selected;
    }
    return exists?tg_set_result_kind(i,"1",TG_RESULT_BOOLEAN):tg_set_result(i,level,TG_OK);
}
/* Preserve first insertion order while replacing duplicate values. */
static int dict_items(tg_interp *i,const char *p,int size_only) {
    char key[MAX_WORD],value[MAX_WORD],out[MAX_WORD]="";
    struct entry {char *key,*value;} *entries=calloc(MAX_WORD,sizeof *entries);
    if(!entries) return tg_set_result(i,"out of memory",TG_ERROR);
    size_t count=0;
    const char *error=NULL;
    int rc;
    while((rc=tg_list_next(&p,key,sizeof key))>0) {
        rc=tg_list_next(&p,value,sizeof value);
        if(rc<=0) { error=rc?"invalid or unsupported list":"missing value to go with key"; break; }
        size_t k=0;
        while(k<count&&strcmp(entries[k].key,key)) k++;
        if(k==count) {
            if(count==MAX_WORD) { error="dictionary too large"; break; }
            entries[k].key=malloc(strlen(key)+1);
            if(!entries[k].key) { error="out of memory"; break; }
            strcpy(entries[k].key,key);
            count++;
        }
        char *v=realloc(entries[k].value,strlen(value)+1);
        if(!v) { error="out of memory"; break; }
        entries[k].value=v;
        strcpy(v,value);
    }
    if(rc<0) error="invalid or unsupported list";
    for(size_t k=0;k<count;k++) {
        if(!error&&!size_only&&(!tg_list_append(out,sizeof out,entries[k].key)||
           !tg_list_append(out,sizeof out,entries[k].value))) error="dictionary too large";
        free(entries[k].key);
        free(entries[k].value);
    }
    free(entries);
    if(error) return tg_set_result(i,error,TG_ERROR);
    if(size_only) snprintf(out,sizeof out,"%zu",count);
    return tg_set_result_kind(i,out,size_only?TG_RESULT_INTEGER:TG_RESULT_LIST);
}
int tg_list_command(tg_interp *i,size_t n,char **a) {
    if(n>=2&&!strcmp(a[0],"string")&&!strcmp(a[1],"length"))
        return n==3?string_length(i,a[2]):
            tg_set_result(i,"wrong # args: should be \"string length string\"",TG_ERROR);
    if(n>=2&&!strcmp(a[0],"dict")) {
        if(n==3&&!strcmp(a[1],"size")) return dict_items(i,a[2],1);
        int exists=!strcmp(a[1],"exists");
        if(exists||!strcmp(a[1],"get")) {
            if(n<3||(exists&&n<4)) return tg_set_result(i,exists?
                "wrong # args: should be \"dict exists dictionary key ?key ...?\"":
                "wrong # args: should be \"dict get dictionary ?key ...?\"",TG_ERROR);
            if(n==3) return dict_items(i,a[2],0);
            return dict_lookup(i,n,a,exists);
        }
    }
    char b[MAX_WORD]="",item[MAX_WORD],selected[MAX_WORD]="";
    if(!strcmp(a[0],"list")) {
        for(size_t k=1;k<n;k++) if(!tg_list_append(b,sizeof b,a[k]))
            return tg_set_result(i,"list too long",TG_ERROR);
        return tg_set_result_kind(i,b,TG_RESULT_LIST);
    }
    int index=!strcmp(a[0],"lindex"),length=!strcmp(a[0],"llength");
    if(!index&&!length) return -1;
    if((length&&n!=2)||(index&&n!=3)) return tg_set_result(i,"wrong # args",TG_ERROR);
    long wanted=-1; int last=0;
    if(index) {
        if(!strcmp(a[2],"end")) last=1;
        else {
            char *end; errno=0; wanted=strtol(a[2],&end,10);
            if(errno||end==a[2]||*end) return tg_set_result(i,"unsupported list index",TG_ERROR);
        }
    }
    const char *p=a[1]; long count=0; int rc;
    while((rc=tg_list_next(&p,item,sizeof item))>0) {
        if(last||count==wanted) strcpy(selected,item);
        count++;
    }
    if(rc<0) return tg_set_result(i,"invalid or unsupported list",TG_ERROR);
    if(index) return tg_set_result(i,selected,TG_OK);
    snprintf(b,sizeof b,"%ld",count); return tg_set_result_kind(i,b,TG_RESULT_INTEGER);
}
