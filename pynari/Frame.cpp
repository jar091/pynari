// ======================================================================== //
// Copyright 2024-2026 Ingo Wald                                            //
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

#include "pynari/Frame.h"
#if PYNARI_HAVE_CUDA
# include <cuda_runtime.h>
#endif

namespace pynari {

  Frame::Frame(Device::SP device)
    : Object(device)
  {
    handle = anari::newObject<anari::Frame>(device->handle);
    anari::setParameter(device->handle, handle, "channel.color",
                        (anari::DataType)ANARI_UFIXED8_RGBA_SRGB);
  }

  Frame::~Frame()
  {
    /* do NOT anariRelease() our handle here, for two reasons: First,
       this should have been released already in 'releaseFromApp()',
       when the app called pynari_object.release() (as it _should_
       have done). Second, even if the app 'forgot' to do that we want
       this to be detected and handled cleanly by device and parent
       object:: code, so let's not interfere with this here. */
    if (handle)
      // this should always be called in the specific object's constructor, not here.
      fallbackDestructAndWarn(toString());
  }
  
  std::string Frame::toString() const
  { return "pynari::Frame"; }
  
  void Frame::render()
  {
    assertThisObjectIsValid();
    const size_t errorsBefore = error_count();
    {
      const Device::SP keepAlive = device;
      const ANARIFrame frame = (ANARIFrame)handle;
      py::gil_scoped_release releaseGIL;
      anariRenderFrame(keepAlive->handle, frame);
      anariFrameReady(keepAlive->handle, frame, ANARI_WAIT);
    }
    if (raise_on_error() && error_count() != errorsBefore) {
      std::string message = "pynari: the device reported errors while rendering:";
      for (const std::string &error : take_errors())
        message += "\n  " + error;
      throw std::runtime_error(message);
    }
  }

  void Frame::renderAsync()
  {
    assertThisObjectIsValid();
    const Device::SP keepAlive = device;
    const ANARIFrame frame = (ANARIFrame)handle;
    py::gil_scoped_release releaseGIL;
    anariRenderFrame(keepAlive->handle, frame);
  }

  bool Frame::ready(bool wait)
  {
    assertThisObjectIsValid();
    const Device::SP keepAlive = device;
    const ANARIFrame frame = (ANARIFrame)handle;
    py::gil_scoped_release releaseGIL;
    return anariFrameReady(keepAlive->handle, frame,
                           wait ? ANARI_WAIT : ANARI_NO_WAIT) != 0;
  }

  void Frame::discard()
  {
    assertThisObjectIsValid();
    const Device::SP keepAlive = device;
    const ANARIFrame frame = (ANARIFrame)handle;
    py::gil_scoped_release releaseGIL;
    anariDiscardFrame(keepAlive->handle, frame);
  }

  uint64_t Frame::map(const std::string &channel)
  {
    ANARIDataType pixelType;
    uint32_t width, height;
    const void *ptr = anariMapFrame(device->handle, (ANARIFrame)handle,
                                    channel.c_str(), &width, &height, &pixelType);
    return (uint64_t)ptr;
  }
  
  void Frame::unmap(const std::string &channel)
  {
    anariUnmapFrame(device->handle, (ANARIFrame)handle, channel.c_str());
  }

  void Frame::readGPU(uint64_t devicePtr, const std::string &channel)
  {
#if PYNARI_HAVE_CUDA
    size_t numBytes = 0;
    void *destPtr = (void *)devicePtr;
    uint32_t width, height;
    ANARIDataType pixelType;
    const void *srcPtr
      = anariMapFrame(device->handle,(ANARIFrame)this->handle,
                      channel.c_str(),
                      &width,&height,&pixelType);

    if (pixelType == ANARI_UFIXED8_VEC4 ||
        pixelType == ANARI_UFIXED8_RGBA_SRGB)
      numBytes = width*height*sizeof(uint32_t);
    else
      throw std::runtime_error
        ("pynari::FRame::readGPU currently only supporting frame buffers "
         "of format "
         "'ANARI_UFIXED8_VEC4', or "
         "'ANARI_UFIXED8_RGBA_SRGB'");
    
    cudaMemcpy(destPtr,srcPtr,numBytes,cudaMemcpyDefault);
    anariUnmapFrame(device->handle,(ANARIFrame)handle,channel.c_str());
#else
    throw std::runtime_error("pnari::Frame::readGPU() requires building with CUDA support");
#endif
  }
  
  py::object Frame::get(const std::string &channelName)
  {
    if (channelName == "channel.color") {
      assertThisObjectIsValid();
      uint32_t width = 0, height = 0;
      ANARIDataType pixelType = ANARI_UNKNOWN;

      const void *mapped = nullptr;
      {
        const Device::SP keepAlive = device;
        const ANARIFrame frameHandle = (ANARIFrame)this->handle;
        py::gil_scoped_release releaseGIL;
        mapped = anariMapFrame(keepAlive->handle,frameHandle,
                               "channel.color",
                               &width,&height,&pixelType);
      }
      if (!mapped)
        throw std::runtime_error("the device could not map 'channel.color'");
      py::object frame;
      if (pixelType == ANARI_FLOAT32_VEC4) {
        frame
          = py::array_t<float>(
                               /* numpy shape */
                               {(int)height,(int)width,4},
                               /*! C strides */
                               {width*4*sizeof(float),
                                4*sizeof(float),
                                sizeof(float)},
                               (float*)mapped);
      }
      else if (pixelType == ANARI_UFIXED8_VEC4
               ||
               pixelType == ANARI_UFIXED8_RGBA_SRGB) {
        frame
          = py::array_t<uint8_t>(
                                  /* numpy shape */
                                  {(int)height,(int)width,4},
                                  /*! C strides */
                                  {width*4*sizeof(uint8_t),
                                   4*sizeof(uint8_t),
                                   sizeof(uint8_t)},
                                  (uint8_t*)mapped);
      }
      else {
        throw std::runtime_error("currently only supporting frame buffers "
                                 "of format 'ANARI_FLOAT32_VEC4', "
                                 "'ANARI_UFIXED8_VEC4', or "
                                 "'ANARI_UFIXED8_RGBA_SRGB'");
      }

      anariUnmapFrame(device->handle,(ANARIFrame)handle,"channel.color");
      return frame;
    }

    // all other channels (depth, normal, albedo, ids): an array of
    // shape (height,width[,components]), None if the device does not
    // have the channel
    assertThisObjectIsValid();
    uint32_t width = 0, height = 0;
    ANARIDataType pixelType = ANARI_UNKNOWN;
    const void *mapped = nullptr;
    {
      const Device::SP keepAlive = device;
      const ANARIFrame frame = (ANARIFrame)handle;
      py::gil_scoped_release releaseGIL;
      mapped = anariMapFrame(keepAlive->handle,frame,channelName.c_str(),
                             &width,&height,&pixelType);
    }
    if (!mapped)
      return py::none();
    const int components = (int)anari::componentsOf(pixelType);
    py::object result = py::none();
    std::vector<py::ssize_t> shape = {(py::ssize_t)height,(py::ssize_t)width};
    if (components > 1)
      shape.push_back(components);
    switch (pixelType) {
    case ANARI_FLOAT32:
    case ANARI_FLOAT32_VEC2:
    case ANARI_FLOAT32_VEC3:
    case ANARI_FLOAT32_VEC4:
      result = py::array_t<float>(shape,(const float*)mapped);
      break;
    case ANARI_UINT32:
      result = py::array_t<uint32_t>(shape,(const uint32_t*)mapped);
      break;
    case ANARI_FIXED16_VEC2:
    case ANARI_FIXED16_VEC3:
      result = py::array_t<int16_t>(shape,(const int16_t*)mapped);
      break;
    case ANARI_UFIXED8_VEC3:
    case ANARI_UFIXED8_VEC4:
    case ANARI_UFIXED8_RGB_SRGB:
    case ANARI_UFIXED8_RGBA_SRGB:
      result = py::array_t<uint8_t>(shape,(const uint8_t*)mapped);
      break;
    default:
      break;
    }
    anariUnmapFrame(device->handle,(ANARIFrame)handle,channelName.c_str());
    return result;
  }

}
