#include "machine_info.h"

#include <string>

#include <sys/attr.h>
#include <sys/sysctl.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <uuid/uuid.h>

#include <ApplicationServices/ApplicationServices.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>

std::string exc_value("invalid");

std::string read_sysctl(char const* name)
{
  size_t size = 0;
  if (sysctlbyname(name, NULL, &size, NULL, 0) != 0 || size == 0)
  {
    return exc_value;
  }
  std::string value(size, '\0');
  if (sysctlbyname(name, &value[0], &size, NULL, 0) != 0)
  {
    return exc_value;
  }
  value = value.c_str(); // drop the null terminator
  return value.empty() ? exc_value : value;
}

/* The I/O Registry holds what Windows and Linux read from SMBIOS, which Macs do not have.
   Properties are text, or bytes holding text. */
std::string read_registry(char const* path, CFStringRef key)
{
  // MACH_PORT_NULL is the default port: its named constant changed in macOS 12
  io_registry_entry_t entry = IORegistryEntryFromPath(MACH_PORT_NULL, path);
  if (entry == MACH_PORT_NULL)
  {
    return exc_value;
  }
  CFTypeRef property = IORegistryEntryCreateCFProperty(entry, key, kCFAllocatorDefault, 0);
  IOObjectRelease(entry);
  if (property == NULL)
  {
    return exc_value;
  }

  std::string value;
  if (CFGetTypeID(property) == CFStringGetTypeID())
  {
    char buffer[256];
    if (CFStringGetCString((CFStringRef)property, buffer, sizeof(buffer), kCFStringEncodingUTF8))
    {
      value = buffer;
    }
  }
  else if (CFGetTypeID(property) == CFDataGetTypeID())
  {
    CFDataRef data = (CFDataRef)property;
    value.assign((char const*)CFDataGetBytePtr(data), CFDataGetLength(data));
    value = value.c_str(); // drop the null terminator
  }
  CFRelease(property);
  return value.empty() ? exc_value : value;
}

std::string read_volume_uuid(char const* path)
{
  struct attrlist attributes = {};
  attributes.bitmapcount = ATTR_BIT_MAP_COUNT;
  attributes.volattr = ATTR_VOL_INFO | ATTR_VOL_UUID;
  struct __attribute__((packed))
  {
    u_int32_t length;
    uuid_t uuid;
  } result;
  if (getattrlist(path, &attributes, &result, sizeof(result), 0) != 0)
  {
    return exc_value;
  }
  uuid_string_t text;
  uuid_unparse_upper(result.uuid, text);
  return text;
}

/* Real pixels, as on Windows, not the points of a Retina display */
std::string display_size(size_t (*measure)(CGDisplayModeRef))
{
  CGDisplayModeRef mode = CGDisplayCopyDisplayMode(CGMainDisplayID());
  if (mode == NULL)
  {
    return exc_value;
  }
  std::string size = std::to_string(measure(mode));
  CGDisplayModeRelease(mode);
  return size;
}

bool machine_info_init()
{
  return true;
}

bool machine_info_free()
{
  return true;
}

std::string machine_info_uuid()
{
  return read_registry("IOService:/", CFSTR("IOPlatformUUID"));
}

std::string machine_info_model()
{
  return read_sysctl("hw.model");
}

std::string machine_info_manufacturer()
{
  return "Apple Inc.";
}

std::string machine_info_display_width()
{
  return display_size(CGDisplayModeGetPixelWidth);
}

std::string machine_info_display_height()
{
  return display_size(CGDisplayModeGetPixelHeight);
}

/* Apple silicon memory is part of the chip and has no serial number */
std::string machine_info_memory_serial0()
{
  return exc_value;
}

std::string machine_info_motherboard_vendor()
{
  return "Apple Inc.";
}

std::string machine_info_motherboard_name()
{
  return read_sysctl("hw.target");
}

std::string machine_info_disks_controllerid()
{
  return exc_value;
}

/* The volume with the user's files. "/" is a read-only system volume that macOS replaces when it updates */
std::string machine_info_disks_vserial()
{
  return read_volume_uuid("/System/Volumes/Data");
}

std::string machine_info_bios_manufacturer()
{
  return "Apple Inc.";
}

std::string machine_info_bios_smbbversion()
{
  // The firmware version changes with macOS updates; it is reported in bios.version
  return exc_value;
}

std::string machine_info_bios_serial()
{
  return read_registry("IOService:/", CFSTR("IOPlatformSerialNumber"));
}

std::string machine_info_bios_description()
{
  return exc_value;
}

std::string machine_info_bios_date()
{
  return exc_value;
}

std::string machine_info_bios_version()
{
  return read_registry("IODeviceTree:/chosen", CFSTR("system-firmware-version"));
}

std::string machine_info_processor_name()
{
  return read_sysctl("machdep.cpu.brand_string");
}

/* Apple silicon does not expose one */
std::string machine_info_processor_id()
{
  return exc_value;
}

std::string machine_info_os_type()
{
  struct utsname name;
  return uname(&name) == 0 ? name.sysname : exc_value;
}

std::string machine_info_os_version()
{
  struct utsname name;
  return uname(&name) == 0 ? name.release : exc_value;
}
