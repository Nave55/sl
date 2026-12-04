  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> sum() const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(arr[0]);
    Rtype ttl = 0;
    for (size_t i = 0; i < len; ++i) ttl += static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> sum(size_t start, size_t end) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = 0;
    for (size_t i = start; i < end; ++i) ttl += static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> product() const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(arr[0]);
    Rtype ttl = 1;
    for (size_t i = 0; i < len; ++i) ttl *= static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype>
    requires std::is_arithmetic_v<Rtype> && std::is_arithmetic_v<T>
  std::optional<Rtype> product(size_t start, size_t end) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = 1;
    for (size_t i = start; i < end; ++i) ttl *= static_cast<Rtype>(arr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> foldl(Rtype init, Fn fn) const noexcept {
    if (len == 0) return std::nullopt;
    Rtype ttl = init;
    for (size_t i = 0; i < len; ++i) fn(ttl, arr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> foldl(size_t start, size_t end, Rtype init, Fn fn) const noexcept {
    if (len == 0 || start > len || end > len || start > end) return std::nullopt;
    Rtype ttl = init;
    for (size_t i = start; i < end; ++i) fn(ttl, arr[i]);
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> reduce(Fn fn) const noexcept {
    if (len == 0) return std::nullopt;
    if (len == 1) return static_cast<Rtype>(arr[0]);
    Rtype ttl = static_cast<Rtype>(arr[0]);
    for (size_t i = 1; i < len; ++i) fn(ttl, static_cast<Rtype>(arr[i]));
    return ttl;
  }

  template <typename Rtype, typename Fn>
  std::optional<Rtype> reduce(size_t start, size_t end, Fn fn) const noexcept {
    if (len == 0 || start >= end || end > len) return std::nullopt;
    Rtype ttl = static_cast<Rtype>(arr[0]);
    for (size_t i = start + 1; i < end; ++i) fn(ttl, static_cast<Rtype>(arr[i]));
    return ttl;
  }
