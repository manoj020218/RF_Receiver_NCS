#include "identity/ProductIdentity.h"

#include "identity/ProductIdentityConfig.h"

namespace identity {

const ProductIdentity &GetProductIdentity() {
  return kProductIdentityConfig;
}

}  // namespace identity

