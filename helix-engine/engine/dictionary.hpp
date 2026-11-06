#pragma once
#include "object.hpp"
#include "util.hpp"

#if 0

template <typename K, typename V>
class Dictionary : public Object {
public:
	[[nodiscard]] StringView get_class_name() const override;
	void set(const StringView property, const Any &value) override;
	[[nodiscard]] Any get(const StringView property) const override;
	[[nodiscard]] V& operator[](K& k);
	[[nodiscard]] const V& operator[](const K& k) const;
	
private:
	static constexpr bool IsHashType = std::is_convertible_v<K, std::string>;
	using TKey = std::conditional_t<IsHashType, u32, K>;
	std::unordered_map<TKey, V> map_;
public:
};

template <typename K, typename V>
StringView Dictionary<K, V>::get_class_name() const {
	static std::string class_name = std::format("Dictionary<{}, {}>", typeid(K).name(), typeid(V).name());
	return class_name;
}

template <typename K, typename V>
void Dictionary<K, V>::set(const StringView property, const Any &value) {
	
	Object::set(property, value);
}

template <typename K, typename V>
Any Dictionary<K, V>::get(const StringView property) const {
	if constexpr (IsHashType) {
		return map_[hash(property)];
	}
	return Object::get(property);
}

template <typename K, typename V>
V & Dictionary<K, V>::operator[](K &k) {
	if constexpr (IsHashType)
		return map_[hash(k)];
	else
		return map_[k];
}

template <typename K, typename V>
const V & Dictionary<K, V>::operator[](const K &k) const {
	if constexpr (IsHashType)
		return map_[hash(k)];
	else
		return map_[k];
}
#endif