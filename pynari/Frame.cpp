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
#include <cuda_runtime.h>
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
  {
    return "pynari::Frame";
  }

  void Frame::render(bool wait)
  {
    if (!wait)
      return renderAsync();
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

  bool Frame::ready(int waitMask)
  {
    assertThisObjectIsValid();
    const Device::SP keepAlive = device;
    const ANARIFrame frame = (ANARIFrame)handle;
    py::gil_scoped_release releaseGIL;
    return anariFrameReady(keepAlive->handle, frame, (ANARIWaitMask)waitMask)
        != 0;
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
    const void *ptr =
        anariMapFrame(device->handle, (ANARIFrame)handle, channel.c_str(),
                      &width, &height, &pixelType);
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
    const void *srcPtr =
        anariMapFrame(device->handle, (ANARIFrame)this->handle, channel.c_str(),
                      &width, &height, &pixelType);

    if (pixelType == ANARI_UFIXED8_VEC4 || pixelType == ANARI_UFIXED8_RGBA_SRGB)
      numBytes = width * height * sizeof(uint32_t);
    else
      throw std::runtime_error(
          "pynari::FRame::readGPU currently only supporting frame buffers "
          "of format "
          "'ANARI_UFIXED8_VEC4', or "
          "'ANARI_UFIXED8_RGBA_SRGB'");

    cudaMemcpy(destPtr, srcPtr, numBytes, cudaMemcpyDefault);
    anariUnmapFrame(device->handle, (ANARIFrame)handle, channel.c_str());
#else
    throw std::runtime_error(
        "pnari::Frame::readGPU() requires building with CUDA support");
#endif
  }

  py::object Frame::get(const std::string &channelName)
  {
    // an array of shape (height,width[,components]). A device does not
    // need to have any channel but the color: None if it does not
    const bool isColor = channelName == "channel.color";
    assertThisObjectIsValid();
    const Device::SP keepAlive = device;
    const ANARIFrame frame = (ANARIFrame)handle;
    uint32_t width = 0, height = 0;
    ANARIDataType pixelType = ANARI_UNKNOWN;
    const void *mapped = nullptr;
    {
      py::gil_scoped_release releaseGIL;
      mapped = anariMapFrame(keepAlive->handle, frame, channelName.c_str(),
                             &width, &height, &pixelType);
    }
    if (!mapped) {
      if (isColor)
        throw std::runtime_error("the device could not map 'channel.color'");
      return py::none();
    }
    py::object result = py::none();
    std::string error;
    try {
      const py::dtype dtype = numpyDTypeOf(pixelType);
      const size_t components = anari::componentsOf(pixelType);
      std::vector<py::ssize_t> shape = {(py::ssize_t)height,
                                        (py::ssize_t)width};
      if (components > 1)
        shape.push_back((py::ssize_t)components);
      // without a base object numpy makes a copy
      result = py::array(dtype, shape, mapped);
    } catch (const std::exception &e) {
      error = e.what();
    }
    anariUnmapFrame(keepAlive->handle, frame, channelName.c_str());
    if (isColor && !error.empty())
      throw std::runtime_error("#pynari: cannot read 'channel.color': " +
                               error);
    return result;
  }

}
