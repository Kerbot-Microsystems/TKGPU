/* Original CPython bridge to the independent TKGPU host ABI. No Tcl/Tk API. */
#define PY_SSIZE_T_CLEAN
#include <Python.h>
#include <stdint.h>
#include <string.h>
#include "TKGPUHost.H"

typedef const char *(*call_fn)(TKGPUHost *,size_t,const char *const *,int *,int *);
typedef int (*split_fn)(TKGPUHost *,const char *,int *,const char ***);
typedef void (*free_fn)(void *);
typedef int (*double_fn)(const char *,double *);
typedef int (*boolean_fn)(const char *,int *);
typedef struct {
    PyObject_HEAD
    TKGPUHost *host;
    call_fn call;
    split_fn split;
    free_fn release;
    double_fn number;
    boolean_fn boolean;
    PyObject *library,*error;
    PyObject *fallback_call,*fallback_getint;
    unsigned long owner;
    int wantobjects;
} NativeCall;

static PyObject *convert(NativeCall *self,const char *value,int kind) {
    if(kind==TKGPU_HOST_INTEGER) return PyLong_FromString((char *)value,NULL,10);
    if(kind==TKGPU_HOST_DOUBLE) {
        double result;
        if(!self->number(value,&result)) return PyFloat_FromDouble(result);
    } else if(kind==TKGPU_HOST_BOOLEAN) {
        int result;
        if(!self->boolean(value,&result)) return PyBool_FromLong(result);
    } else if(kind==TKGPU_HOST_LIST||kind==TKGPU_HOST_INT_LIST||kind==TKGPU_HOST_DOUBLE_LIST) {
        int count=0;
        const char **items=NULL;
        if(!self->split(self->host,value,&count,&items)) {
            PyObject *result=PyTuple_New(count);
            for(int k=0;result&&k<count;k++) {
                int element=kind==TKGPU_HOST_LIST?TKGPU_HOST_STRING:
                    kind==TKGPU_HOST_INT_LIST?TKGPU_HOST_INTEGER:TKGPU_HOST_DOUBLE;
                PyObject *item=convert(self,items[k],element);
                if(!item) { Py_CLEAR(result); break; }
                PyTuple_SET_ITEM(result,k,item);
            }
            self->release((void *)items);
            return result;
        }
    } else return PyUnicode_FromString(value);
    PyErr_SetString(self->error,"Invalid TKGPU typed result");
    return NULL;
}

static PyObject *invoke_words(NativeCall *self,PyObject *words,int tagged) {
    if(!self->host) { PyErr_SetString(self->error,"TKGPU host is closed"); return NULL; }
    PyObject *tuple=PySequence_Tuple(words);
    if(!tuple) return NULL;
    Py_ssize_t size=PyTuple_GET_SIZE(tuple),count=0;
    const char *values[1024];
    if(size>1024) { Py_DECREF(tuple); Py_RETURN_NOTIMPLEMENTED; }
    for(;count<size;count++) {
        PyObject *word=PyTuple_GET_ITEM(tuple,count);
        if(word==Py_None) break;
        const char *data;
        Py_ssize_t length;
        if(PyUnicode_CheckExact(word)) data=PyUnicode_AsUTF8AndSize(word,&length);
        else if(PyBytes_CheckExact(word)) {
            data=PyBytes_AS_STRING(word); length=PyBytes_GET_SIZE(word);
        } else { Py_DECREF(tuple); Py_RETURN_NOTIMPLEMENTED; }
        if(!data) { Py_DECREF(tuple); return NULL; }
        if(memchr(data,0,(size_t)length)) {
            Py_DECREF(tuple);
            PyErr_SetString(PyExc_ValueError,"TKGPU host ABI 1 does not accept embedded NUL");
            return NULL;
        }
        values[count]=data;
    }
    if(!count) { Py_DECREF(tuple); return PyUnicode_FromString(""); }
    int status=TKGPU_HOST_ERROR,kind=TKGPU_HOST_STRING;
    const char *result;
    Py_BEGIN_ALLOW_THREADS
    result=self->call(self->host,(size_t)count,values,&status,&kind);
    Py_END_ALLOW_THREADS
    PyObject *output=NULL;
    if(status||!result) PyErr_SetString(self->error,result&&*result?result:"TKGPU operation failed");
    else output=convert(self,result,tagged?kind:TKGPU_HOST_STRING);
    Py_DECREF(tuple);
    return output;
}

static PyObject *invoke(NativeCall *self,PyObject *args,PyObject *kwargs) {
    PyObject *words;
    int tagged;
    if(kwargs&&PyDict_Size(kwargs)) {
        PyErr_SetString(PyExc_TypeError,"Native TKGPU calls accept positional arguments only");
        return NULL;
    }
    if(!PyArg_ParseTuple(args,"Op",&words,&tagged)) return NULL;
    return invoke_words(self,words,tagged);
}

static PyObject *fallback(NativeCall *self,PyObject *method,PyObject *args) {
    PyObject *bound=method?PyObject_CallNoArgs(method):NULL;
    if(!bound||bound==Py_None) {
        Py_XDECREF(bound);
        if(!PyErr_Occurred()) PyErr_SetString(self->error,"TKGPU Python host is unavailable");
        return NULL;
    }
    PyObject *result=PyObject_CallObject(bound,args);
    Py_DECREF(bound);
    return result;
}
static int word_is(PyObject *word,const char *literal) {
    return PyUnicode_CheckExact(word)&&PyUnicode_CompareWithASCIIString(word,literal)==0;
}
static PyObject *tkcall(NativeCall *self,PyObject *args) {
    PyObject *words=args;
    if(PyTuple_GET_SIZE(args)==1&&PyTuple_Check(PyTuple_GET_ITEM(args,0)))
        words=PyTuple_GET_ITEM(args,0);
    if(self->owner==PyThread_get_thread_ident()&&PyTuple_GET_SIZE(words)==3) {
        PyObject *command=PyTuple_GET_ITEM(words,0),*op=PyTuple_GET_ITEM(words,1);
        if((word_is(command,"winfo")&&word_is(op,"exists"))||
           (PyUnicode_CheckExact(command)&&PyUnicode_GET_LENGTH(command)>0&&
            PyUnicode_ReadChar(command,0)=='.'&&word_is(op,"cget"))) {
            PyObject *result=invoke_words(self,words,self->wantobjects);
            if(result!=Py_NotImplemented) return result;
            Py_DECREF(result);
        }
    }
    return fallback(self,self->fallback_call,args);
}
static PyObject *tkgetint(NativeCall *self,PyObject *args) {
    if(self->owner==PyThread_get_thread_ident()&&PyTuple_GET_SIZE(args)==1&&
       PyLong_CheckExact(PyTuple_GET_ITEM(args,0))) {
        if(!self->host) { PyErr_SetString(self->error,"TKGPU host is closed"); return NULL; }
        return Py_NewRef(PyTuple_GET_ITEM(args,0));
    }
    return fallback(self,self->fallback_getint,args);
}
static PyObject *attach(NativeCall *self,PyObject *args) {
    PyObject *call,*getint;
    int wantobjects;
    if(!PyArg_ParseTuple(args,"OOp",&call,&getint,&wantobjects)) return NULL;
    if(!PyCallable_Check(call)||!PyCallable_Check(getint)) {
        PyErr_SetString(PyExc_TypeError,"Expected weak bound methods"); return NULL;
    }
    Py_INCREF(call); Py_XSETREF(self->fallback_call,call);
    Py_INCREF(getint); Py_XSETREF(self->fallback_getint,getint);
    self->owner=PyThread_get_thread_ident(); self->wantobjects=wantobjects;
    Py_RETURN_NONE;
}
static PyObject *wantobjects(NativeCall *self,PyObject *arg) {
    int flag=PyObject_IsTrue(arg);
    if(flag<0) return NULL;
    self->wantobjects=flag; Py_RETURN_NONE;
}
static PyObject *close_call(NativeCall *self,PyObject *ignored) {
    (void)ignored; self->host=NULL; Py_RETURN_NONE;
}
static void destroy_call(NativeCall *self) {
    Py_XDECREF(self->library); Py_XDECREF(self->error);
    Py_XDECREF(self->fallback_call); Py_XDECREF(self->fallback_getint);
    Py_TYPE(self)->tp_free((PyObject *)self);
}
static PyMethodDef call_methods[]={
    {"close",(PyCFunction)close_call,METH_NOARGS,"Invalidate the borrowed host handle."},
    {"attach",(PyCFunction)attach,METH_VARARGS,"Attach weak Tkinter fallback methods."},
    {"tkcall",(PyCFunction)tkcall,METH_VARARGS,"Dispatch common live widget queries directly."},
    {"tkgetint",(PyCFunction)tkgetint,METH_VARARGS,"Reuse integer results without another conversion."},
    {"wantobjects",(PyCFunction)wantobjects,METH_O,"Set the Tkinter query conversion mode."},
    {NULL,NULL,0,NULL}
};
static PyTypeObject call_type={PyVarObject_HEAD_INIT(NULL,0) .tp_name="tkgpu._accelerator.NativeCall"};

static PyObject *bind_call(PyObject *module,PyObject *args) {
    (void)module;
    PyObject *handle,*library,*error,*call,*split,*release,*number,*boolean;
    if(!PyArg_ParseTuple(args,"OOOOOOOO",&handle,&library,&error,&call,&split,&release,&number,&boolean)) return NULL;
    NativeCall *self=PyObject_New(NativeCall,&call_type);
    if(!self) return NULL;
    self->library=self->error=NULL;
    self->fallback_call=self->fallback_getint=NULL;
    self->owner=PyThread_get_thread_ident(); self->wantobjects=0;
    self->host=PyLong_AsVoidPtr(handle);
    self->call=(call_fn)(uintptr_t)PyLong_AsVoidPtr(call);
    self->split=(split_fn)(uintptr_t)PyLong_AsVoidPtr(split);
    self->release=(free_fn)(uintptr_t)PyLong_AsVoidPtr(release);
    self->number=(double_fn)(uintptr_t)PyLong_AsVoidPtr(number);
    self->boolean=(boolean_fn)(uintptr_t)PyLong_AsVoidPtr(boolean);
    if(PyErr_Occurred()) { Py_DECREF(self); return NULL; }
    if(!self->host||!self->call||!self->split||!self->release||!self->number||!self->boolean||!PyExceptionClass_Check(error)) {
        Py_DECREF(self); PyErr_SetString(PyExc_ValueError,"Invalid native TKGPU bridge binding"); return NULL;
    }
    Py_INCREF(library); self->library=library;
    Py_INCREF(error); self->error=error;
    return (PyObject *)self;
}
static PyMethodDef methods[]={
    {"bind",bind_call,METH_VARARGS,"Bind already negotiated host ABI function pointers."},
    {NULL,NULL,0,NULL}
};
static struct PyModuleDef module={PyModuleDef_HEAD_INIT,"_accelerator",NULL,-1,methods,NULL,NULL,NULL,NULL};
PyMODINIT_FUNC PyInit__accelerator(void) {
    call_type.tp_name="tkgpu._accelerator.NativeCall";
    call_type.tp_basicsize=sizeof(NativeCall);
    call_type.tp_flags=Py_TPFLAGS_DEFAULT;
    call_type.tp_call=(ternaryfunc)invoke;
    call_type.tp_dealloc=(destructor)destroy_call;
    call_type.tp_methods=call_methods;
    if(PyType_Ready(&call_type)<0) return NULL;
    return PyModule_Create(&module);
}
