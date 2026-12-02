// ======================================================================== //
// Copyright 2024++ Ingo Wald                                               //
//                                                                          //
// Licensed under the Apache License, Version 2.0 (the "License");          //
// you may not use this file except in compliance with the License.         //
// You may obtain a copy of the License at                                  //
//                                                                          //
//     http://www.apache.org/licenses/LICENSE-2.0                           //
//                                                                          //
// Unless required by applicable law or agreed to in writing, software      //
// distributed under the License is distributed on an "AS IS" BASIS,        //
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied. //
// See the License for the specific language governing permissions and      //
// limitations under the License.                                           //
// ======================================================================== //

#include "pynari/Context.h"
#include "pynari/Camera.h"
#include "pynari/Renderer.h"
#include "pynari/Surface.h"
#include "pynari/Material.h"
#include "pynari/Light.h"
#include "pynari/Sampler.h"
#include "pynari/World.h"
#include "pynari/Frame.h"
#include "pynari/Group.h"
#include "pynari/Geometry.h"
#include "pynari/Instance.h"
#include "pynari/Array.h"
#include "pynari/SpatialField.h"
#include "pynari/Volume.h"
#ifdef _WIN32
# include <windows.h>
#else
# include <dlfcn.h>
#endif
#include <algorithm>
#include <atomic>
#include <mutex>
#ifdef PYNARI_HAVE_CUDA
# include <cuda_runtime.h>
#endif

#define DEFAULT_DEVICE "barney"

// extern "C" ANARIDevice createAnariDeviceBarney();

namespace pynari {

  /*! returns the value of PYNARI_LOG_LEVEL (or, for backwards
      compatibility, PYNARI_DBG) as an integer; 0 if not set. Levels:
      0 - only errors (default)
      1 - also warnings (and pynari's own logging)
      2 - also performance warnings and info messages
      3 - also debug messages */
  int readDebugEnvVar()
  {
    const char *flag = getenv("PYNARI_LOG_LEVEL");
    if (!flag)
      flag = getenv("PYNARI_DBG");
    if (!flag || !*flag) return 0;
    try {
      return std::stoi(flag);
    } catch (...) {
      return 1;
    }
  }

  int log_level()
  {
    static int cachedValue = readDebugEnvVar();
    return cachedValue;
  }

  bool logging_enabled()
  {
    return log_level() > 0;
  }

  // Errors reported through the status callback. The callback has no
  // per-device user data, so the record is process wide.
  static std::mutex errorMutex;
  static std::vector<std::string> recentErrors;
  static size_t numErrors = 0;

  static void recordError(const char *message)
  {
    std::lock_guard<std::mutex> lock(errorMutex);
    ++numErrors;
    recentErrors.emplace_back(message ? message : "");
    if (recentErrors.size() > 100)
      recentErrors.erase(recentErrors.begin());
  }

  size_t error_count()
  {
    std::lock_guard<std::mutex> lock(errorMutex);
    return numErrors;
  }

  std::vector<std::string> take_errors()
  {
    std::lock_guard<std::mutex> lock(errorMutex);
    std::vector<std::string> errors;
    errors.swap(recentErrors);
    return errors;
  }

  static bool &raiseOnErrorFlag()
  {
    static bool flag = [] {
      const char *value = getenv("PYNARI_RAISE_ON_ERROR");
      return value && *value && std::string(value) != "0";
    }();
    return flag;
  }

  bool raise_on_error()
  {
    return raiseOnErrorFlag();
  }

  void set_raise_on_error(bool enable)
  {
    raiseOnErrorFlag() = enable;
  }

  static bool &exitOnFatalErrorFlag()
  {
    static bool flag = true;
    return flag;
  }

  bool exit_on_fatal_error()
  {
    return exitOnFatalErrorFlag();
  }

  void set_exit_on_fatal_error(bool enable)
  {
    exitOnFatalErrorFlag() = enable;
  }

  // Messages for take_messages(), see common.h.
  static std::atomic<int> messageQueueVerbosity{0};
  static std::vector<std::tuple<int,int,std::string>> queuedMessages;

  void set_message_queue(int verbosity)
  {
    messageQueueVerbosity = verbosity;
  }

  std::vector<std::tuple<int,int,std::string>> take_messages()
  {
    std::lock_guard<std::mutex> lock(errorMutex);
    std::vector<std::tuple<int,int,std::string>> result;
    result.swap(queuedMessages);
    return result;
  }

  /*! returns whether messages are queued instead of printed */
  static bool queueMessage(ANARIStatusSeverity severity, int code,
                           const char *message)
  {
    const int wanted = messageQueueVerbosity;
    if (wanted == 0)
      return false;
    int verbosity = 4;
    switch (severity) {
    case ANARI_SEVERITY_FATAL_ERROR:
    case ANARI_SEVERITY_ERROR:               verbosity = 1; break;
    case ANARI_SEVERITY_WARNING:             verbosity = 2; break;
    case ANARI_SEVERITY_PERFORMANCE_WARNING:
    case ANARI_SEVERITY_INFO:                verbosity = 3; break;
    default: break;
    }
    if (verbosity <= wanted) {
      std::lock_guard<std::mutex> lock(errorMutex);
      queuedMessages.emplace_back(verbosity,code,message ? message : "");
      if (queuedMessages.size() > 1000)
        queuedMessages.erase(queuedMessages.begin());
    }
    return true;
  }

  static void statusFunc(const void * /*userData*/,
                         ANARIDevice /*device*/,
                         ANARIObject source,
                         ANARIDataType /*sourceType*/,
                         ANARIStatusSeverity severity,
                         ANARIStatusCode code,
                         const char *message)
  {
#ifndef NDEBUG
    const int level = std::max(log_level(), 3);
#else
    const int level = log_level();
#endif
    if (queueMessage(severity,(int)code,message)) {
      if (severity == ANARI_SEVERITY_FATAL_ERROR
          || severity == ANARI_SEVERITY_ERROR)
        recordError(message);
      if (severity != ANARI_SEVERITY_FATAL_ERROR || !exitOnFatalErrorFlag())
        return;
    }
    if (severity == ANARI_SEVERITY_FATAL_ERROR) {
      fprintf(stderr, "[FATAL][%p] %s\n", source, message);
      if (exitOnFatalErrorFlag())
        std::exit(1);
      recordError(message);
    } else if (severity == ANARI_SEVERITY_ERROR) {
      fprintf(stderr, "[ERROR][%p] %s\n", source, message);
      recordError(message);
    } else if (severity == ANARI_SEVERITY_WARNING && level >= 1) {
      fprintf(stderr, "[WARN ][%p] %s\n", source, message);
    } else if (severity == ANARI_SEVERITY_PERFORMANCE_WARNING && level >= 2) {
      fprintf(stderr, "[PERF ][%p] %s\n", source, message);
    } else if (severity == ANARI_SEVERITY_INFO && level >= 2) {
      fprintf(stderr, "[INFO ][%p] %s\n", source, message);
    } else if (severity == ANARI_SEVERITY_DEBUG && level >= 3) {
      fprintf(stderr, "[DEBUG][%p] %s\n", source, message);
    }
    fflush(stderr);
  }

  bool has_cuda_capable_gpu() {
#if PYNARI_HAVE_CUDA
    int numGPUs = 0;
    cudaGetDeviceCount(&numGPUs);
    return numGPUs;
#endif
    return false;
  }

  // Libraries are never unloaded: some back-ends register exit handlers
  // or keep global GPU state which does not survive that.
  static anari::Library getLibrary(const std::string &libName)
  {
    static std::mutex mutex;
    static std::map<std::string,anari::Library> libraries;
    std::lock_guard<std::mutex> lock(mutex);
    auto it = libraries.find(libName);
    if (it != libraries.end())
      return it->second;
    anari::Library library = anari::loadLibrary(libName.c_str(), statusFunc);
    if (library)
      libraries[libName] = library;
    return library;
  }

  bool hasLibrary(const std::string &libName)
  {
    return getLibrary(libName) != nullptr;
  }

  std::vector<std::string> getDeviceSubtypes(const std::string &libName)
  {
    std::vector<std::string> result;
    anari::Library library = getLibrary(libName);
    if (!library)
      return result;
    const char **names = anariGetDeviceSubtypes(library);
    while (names && *names)
      result.push_back(*names++);
    return result;
  }

  std::vector<std::string> getDeviceExtensions(const std::string &libName,
                                               const std::string &devName)
  {
    std::vector<std::string> result;
    anari::Library library = getLibrary(libName);
    if (!library)
      return result;
    const char **names = anariGetDeviceExtensions(library,devName.c_str());
    while (names && *names)
      result.push_back(*names++);
    return result;
  }

  anari::Device createDevice(std::string libName,
                             const std::string devName)
  {
    if (libName == "default" || libName == "<default>") {
      char *envLib = getenv("ANARI_LIBRARY");
      libName = envLib ? envLib : "barney";
      libName = envLib ? envLib : DEFAULT_DEVICE;
    }
    if (logging_enabled())
    std::cout << OWL_TERMINAL_LIGHT_GREEN
              << "#pynari: looking for _system_ installed ANARI device '"
              << libName
              << "'"
              << OWL_TERMINAL_DEFAULT << std::endl;
    anari::Library library = getLibrary(libName);
    if (!library)
      throw std::runtime_error("pynari: could not load anari library '"
                               +libName+"'");
    anari::Device _device
      = anari::newDevice(library, devName.c_str());
    if (!_device)
      throw std::runtime_error("pynari: could not create device '"+devName
                               +"' of anari library '"+libName+"'");
    // anariCommitParameters(_device,_device);
    return _device;
  }

  Context::Context(const std::string &explicitLibName, const std::string &subName)
  {
    this->device
      = std::make_shared<Device>(createDevice(explicitLibName,subName));
  }
    
  Context::~Context()
  {
    /* IW - IMPORTANT: explicitly do NOT destroy the actual anari
       device itself, not should we tell that device to release the
       obejcts it still owns, because the python app may still
       actively use some of the objects it created even if the device
       object that crated them already went out of scope and got
       garbage collected (which is exactly what happened to get us to
       where we are right now). Instead, we only release the
       shared_ptr: this will _allow_ the actual device object to die
       if nobody else still needs it, but this keeps it alive if any
       other object is still alive (because that object would itself
       have a shared-ptr to the device object); if _if_ there are any
       objects still alive they always have a valid device object to
       work on
    */ 
    device = {};
  }

  std::shared_ptr<World>
  Context::newWorld()
  {
    return std::make_shared<World>(device);
  }
  
  std::shared_ptr<Frame>
  Context::newFrame()
  {
    return std::make_shared<Frame>(device);
  }
  
  std::shared_ptr<Geometry>
  Context::newGeometry(const std::string &type)
  {
    return std::make_shared<Geometry>(device,type);
  }
  
  std::shared_ptr<Instance>
  Context::newInstance(const std::string &type)
  {
    return std::make_shared<Instance>(device,type);
  }
  
  std::shared_ptr<Renderer>
  Context::newRenderer(const std::string &type)
  {
    return std::make_shared<Renderer>(device,type);
  }
  
  std::shared_ptr<Camera>
  Context::newCamera(const std::string &type)
  {
    return std::make_shared<Camera>(device,type);
  }
  
  std::shared_ptr<Surface>
  Context::newSurface()
  {
    return std::make_shared<Surface>(device);
  }
  
  std::shared_ptr<Volume>
  Context::newVolume(const std::string &type)
  {
    return std::make_shared<Volume>(device,type);
  }
  
  std::shared_ptr<SpatialField>
  Context::newSpatialField(const std::string &type)
  {
    return std::make_shared<SpatialField>(device,type);
  }
  
  std::shared_ptr<Material>
  Context::newMaterial(const std::string &type)
  {
    return std::make_shared<Material>(device,type);
  }
  
  std::shared_ptr<Sampler>
  Context::newSampler(const std::string &type)
  {
    return std::make_shared<Sampler>(device,type);
  }
 
  std::shared_ptr<Light>
  Context::newLight(const std::string &type)
  {
    return std::make_shared<Light>(device,type);
  }
 
  std::shared_ptr<Array>
  Context::newArray_objects(int type, const py::list &list)
  {
    static bool warned = false;
    if (warned == false) {
      std::cout
        << "#pynari: this python app using pynari just called Object::newArray()\n"
        << "#pynari: due to some changes in the ANARI SDK these calls are now (starting\n"
        << "#pynari: with v0.15) any such call should now be replaced with either\n"
        << "#pynari: newArray1D, newArray2D, or newArray3D,\n"
        << "#pynari: depending on what dimensionality the underlying array is\n"
        << "#pynari: supposed to be. I'm trying my best to figure this out, but\n"
        << "#pynari: the better way would be for the app to swtich to the new\n"
        << "#pynari: intended behavior.\n"
        ;
      warned = true;
    }
    return newArray1D_objects(type,list);
  }

  std::shared_ptr<Array>
  Context::newArray1D_objects(int type, const py::list &list)
  {
    std::vector<Object::SP> objects;
    for (auto item : list) {
      Object::SP object = item.cast<Object::SP>();
      assert(object);
      objects.push_back(object);
    }
    return std::make_shared<Array>(device,(anari::DataType)type,objects);
  }
  
  std::shared_ptr<Group>
  Context::newGroup(const py::list &list)
  {
    return std::make_shared<Group>(device,list);
  }

  std::shared_ptr<Array>
  Context::newArray(int type, const py::buffer &buffer)
  { return device->newArray(type,buffer); }
  
  std::shared_ptr<Array>
  Context::newArray1D(int type, const py::buffer &buffer)
  { return device->newArray1D(type,buffer); }
  
  std::shared_ptr<Array>
  Context::newArray2D(int type, const py::buffer &buffer)
  { return device->newArray2D(type,buffer); }
  
  std::shared_ptr<Array>
  Context::newArray3D(int type, const py::buffer &buffer)
  { return device->newArray3D(type,buffer); }
  
  std::shared_ptr<Context> createContext(const std::string &libName,
                                         const std::string &subName)
  { return std::make_shared<Context>(libName,subName); }

  /*! allows to query whether the user has already explicitly called
    contextDestroy. if so, any releases of handles are no longer
    valid because whatever they may have pointed to inside the
    (owl-)context is already dead */
  bool Context::alive()
  {
    return (bool)device;
  }

    /*! this gets called if - and only if - the python app calls
      anariDevice.release(). If so this will go over all the pynari
      object still alive at this moment, and force-release their
      anari handles (the pynari wrapper objects themselves are
      refcoutned by python and may thus stay alive for a while
      longer) */
  void Context::releaseFromApp()
  {
    assert(device && "device already released - app has called release() twice on tsame device?");
    device->releaseFromApp();
    device = {};
  }
  
  std::map<std::string/*desc*/,py::object>
  Context::getParameterInfo(int type,
                            const std::string &subType,
                            const std::string &paramName,
                            int paramType)
  {
    std::map<std::string/*desc*/,py::object> ret;
    
    const char *pDesc = (const char *)anariGetParameterInfo
      (device->handle, type, subType.c_str(), paramName.c_str(), paramType,
       "description", ANARI_STRING);

    std::string desc = pDesc ? pDesc : "";
    py::object descObj = py::cast(desc);
    ret["description"] = descObj;

    const uint8_t *pReqd = (const uint8_t *)anariGetParameterInfo
      (device->handle, type, subType.c_str(), paramName.c_str(), paramType,
       "required", ANARI_BOOL);
    ret["required"] = py::cast(pReqd && *pReqd != 0);
    
    return ret;
  }
  
  
  std::map<std::string/*desc*/,py::object>
  Context::getObjectInfo(int type, const std::string &subtype)
  {
    std::map<std::string,py::object> ret;

    // ------------------------------------------------------------------
    const char *pDesc
      = (const char *)
      anariGetObjectInfo(device->handle, type, subtype.c_str(),
                         "description", ANARI_STRING);
    std::string desc = pDesc ? pDesc : "";
    py::object descObj = py::cast(desc);
    ret["description"] = descObj;

    // ------------------------------------------------------------------
    const ANARIParameter *p
      = (const ANARIParameter *)
      anariGetObjectInfo(device->handle, type, subtype.c_str(),
                         "parameter", ANARI_PARAMETER_LIST);
#if 1
    std::vector<py::object> params;// = { "a","b" };
    if (p)
      while (p->name) {
        std::map<std::string,py::object> paramFields;
        // params.push_back(p->name);
        paramFields["name"] = py::cast(std::string(p->name));
        paramFields["type"] = py::cast((int)p->type);
        paramFields["type_name"] = py::cast(std::string(anari::toString(p->type)));
        params.push_back(py::cast(paramFields));
        p++;
      };
#else
    std::vector<std::string> params;// = { "a","b" };
    if (p) while (p->name) { params.push_back(p->name); p++; };
#endif
    py::object paramsObj = py::cast(params);
    ret["parameters"] = paramsObj;
    
    return ret;
  }
  
  std::vector<std::string> Context::getObjectSubtypes(int type)
  {
    std::vector<std::string> vec;
    const char **ret = anariGetObjectSubtypes(device->handle, type);
    if (ret)
      while (*ret) 
        vec.push_back(*ret++);
    return vec;
  }
  
  void Context::set_ulong(const char *name,
                          int type,
                          uint64_t v)
  {
    switch(type) {
    case ANARI_DATA_TYPE:
      return anari::setParameter(device->handle,device->handle,name,
                                 (anari::DataType)v);
    case ANARI_INT32:
      return anari::setParameter(device->handle,device->handle,name,
                                 (int)v);
    case ANARI_INT64:
      return anari::setParameter(device->handle,device->handle,name,
                                 (int64_t)v);
    case ANARI_UINT64:
      return anari::setParameter(device->handle,device->handle,name,
                                 (uint64_t)v);
    case ANARI_UINT32:
      return anari::setParameter(device->handle,device->handle,name,
                                 (uint)v);
    case ANARI_FLOAT32:
      return anari::setParameter(device->handle,device->handle,name,
                                 (float)v);
    case ANARI_BOOL:
      return anari::setParameter(device->handle,device->handle,name,
                                 (bool)v);
    default:
      throw std::runtime_error
        (std::string(__PRETTY_FUNCTION__)
         +" unsupported type "+to_string((anari::DataType)type));
    }
  }

  void Context::set_float(const char *name,
                          int type,
                          float v)
  {
    switch(type) {
    case ANARI_FLOAT32:
      return anari::setParameter(device->handle,device->handle,name,v);
    default:
      throw std::runtime_error
        (std::string(__PRETTY_FUNCTION__)
         +" unsupported type "+to_string((anari::DataType)type));
    }
  }

  /*! device-level string parameters, e.g. vendor extensions that select
      a backend or variant ('mitsuba.variant', 'computeDevice', ...);
      like all device parameters they need a device.commitParameters()
      to take effect */
  void Context::set_string(const char *name,
                           int type,
                           const std::string &v)
  {
    switch(type) {
    case ANARI_STRING:
      return anari::setParameter(device->handle,device->handle,name,
                                 v.c_str());
    default:
      throw std::runtime_error
        (std::string(__PRETTY_FUNCTION__)
         +" unsupported type "+to_string((anari::DataType)type));
    }
  }

  std::shared_ptr<Array>
  Context::newArrayRaw(int type,
                       const std::vector<uint64_t> &size,
                       const py::buffer &buffer)
  {
    return std::make_shared<Array>(device,(anari::DataType)type,size,buffer);
  }

  std::shared_ptr<Array>
  Context::newInstanceArray(const py::list &groups,
                            const py::buffer &groupIndex,
                            const py::buffer &transforms,
                            const py::list &parameters,
                            const py::list &others)
  {
    std::vector<ANARIGroup> groupHandles;
    for (auto item : groups) {
      Object::SP object = item.cast<Object::SP>();
      if (!object)
        throw std::runtime_error("#pynari: None in a list of objects");
      object->assertThisObjectIsValid();
      groupHandles.push_back((ANARIGroup)object->handle);
    }
    std::vector<ANARIObject> otherHandles;
    for (auto item : others) {
      Object::SP object = item.cast<Object::SP>();
      if (!object)
        throw std::runtime_error("#pynari: None in a list of objects");
      object->assertThisObjectIsValid();
      otherHandles.push_back(object->handle);
    }

    auto numBytesOf = [](const py::buffer_info &info) {
      if (!PyBuffer_IsContiguous(info.view(),'C'))
        throw std::runtime_error("#pynari: newInstanceArray() expects contiguous buffers");
      return size_t(info.size)*size_t(info.itemsize);
    };
    py::buffer_info indexInfo = groupIndex.request();
    const size_t count = numBytesOf(indexInfo)/sizeof(uint32_t);
    const uint32_t *index = (const uint32_t *)indexInfo.ptr;
    py::buffer_info transformInfo = transforms.request();
    if (numBytesOf(transformInfo) != count*16*sizeof(float))
      throw std::runtime_error("#pynari: newInstanceArray() expects 16 floats per instance");
    const float *matrix = (const float *)transformInfo.ptr;
    for (size_t i=0;i<count;i++)
      if (index[i] >= groupHandles.size())
        throw std::runtime_error("#pynari: newInstanceArray() got an invalid group index");
    if (count+otherHandles.size() == 0)
      throw std::runtime_error("#pynari: empty array");

    struct Parameter {
      std::string name;
      ANARIDataType type;
      const char *data;
      size_t stride;
    };
    std::vector<Parameter> params;
    std::vector<py::buffer_info> keepAlive;
    for (auto item : parameters) {
      py::tuple t = item.cast<py::tuple>();
      Parameter p;
      p.name = t[0].cast<std::string>();
      p.type = (ANARIDataType)t[1].cast<int>();
      if (p.type == ANARI_STRING || anari::isObject(p.type))
        throw std::runtime_error("#pynari: newInstanceArray() takes parameters of numbers only");
      p.stride = anari::sizeOf(p.type);
      keepAlive.push_back(t[2].cast<py::buffer>().request());
      if (numBytesOf(keepAlive.back()) != count*p.stride)
        throw std::runtime_error("#pynari: newInstanceArray(): wrong size of parameter '"
                                 +p.name+"'");
      p.data = (const char *)keepAlive.back().ptr;
      params.push_back(p);
    }

    std::vector<ANARIObject> created;
    anari::Array1D array = {};
    const Device::SP dev = device;
    {
      py::gil_scoped_release releaseGIL;
      ANARIDevice d = dev->handle;
      created.reserve(count);
      for (size_t i=0;i<count;i++) {
        ANARIInstance instance = anariNewInstance(d,"transform");
        if (!instance)
          break;
        created.push_back((ANARIObject)instance);
        anariSetParameter(d,instance,"group",ANARI_GROUP,&groupHandles[index[i]]);
        anariSetParameter(d,instance,"transform",ANARI_FLOAT32_MAT4,matrix+16*i);
        for (const Parameter &p : params)
          anariSetParameter(d,instance,p.name.c_str(),p.type,p.data+i*p.stride);
        anariCommitParameters(d,instance);
      }
      if (created.size() == count) {
        array = anariNewArray1D(d,nullptr,nullptr,nullptr,ANARI_INSTANCE,
                                count+otherHandles.size());
        ANARIObject *mapped = array ? (ANARIObject *)anariMapArray(d,array) : nullptr;
        if (mapped) {
          std::copy(created.begin(),created.end(),mapped);
          std::copy(otherHandles.begin(),otherHandles.end(),mapped+count);
          anariUnmapArray(d,array);
        }
      }
      if (!array)
        for (ANARIObject object : created)
          anariRelease(d,object);
    }
    if (!array)
      throw std::runtime_error("#pynari: the device could not create the instances");
    return std::make_shared<Array>(dev,ANARI_INSTANCE,array,std::move(created));
  }

  void Context::unset(const char *name)
  {
    anariUnsetParameter(device->handle,device->handle,name);
  }

  py::object Context::getProperty(const char *name, int type, bool wait)
  {
    const Device::SP keepAlive = device;
    return getPropertyOf(keepAlive->handle,keepAlive->handle,name,type,wait);
  }

  bool Context::hasParameter(int type, const std::string &subtype,
                             const std::string &paramName, int paramType)
  {
    return anariGetParameterInfo
      (device->handle, type, subtype.c_str(), paramName.c_str(), paramType,
       "description", ANARI_STRING) != nullptr;
  }

  void Context::commit()
  {
    const Device::SP keepAlive = device;
    py::gil_scoped_release releaseGIL;
    anariCommitParameters(keepAlive->handle,keepAlive->handle);
  }
  
}
