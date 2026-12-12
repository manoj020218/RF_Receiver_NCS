#pragma once

namespace identity {

struct ProductIdentity {
  const char *productName;
  const char *productShortName;
  const char *productLine;
  const char *category;
  const char *pid;
  const char *firmwareProfile;
  const char *hardwareRevision;
  const char *firmwareVersion;
  const char *defaultDevicePrefix;
  const char *manufacturer;
};

const ProductIdentity &GetProductIdentity();

}  // namespace identity

