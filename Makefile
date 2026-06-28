include $(TOPDIR)/rules.mk

PKG_NAME:=tr69d
PKG_VERSION:=1.0.0
PKG_RELEASE:=1

PKG_BUILD_DIR:=$(BUILD_DIR)/$(PKG_NAME)

include $(INCLUDE_DIR)/package.mk

define Package/tr69d
  SECTION:=net
  CATEGORY:=Network
  TITLE:=Simple TR-069 CWMP client daemon in C++
  DEPENDS:=+libcurl +libuci +libstdcpp
endef

define Package/tr69d/description
  A simple TR-069/CWMP client daemon for OpenWrt written in C++.
  It supports basic Inform, Periodic Inform, empty POST session flow,
  and later Get/Set parameter handling.
endef

define Build/Prepare
	mkdir -p $(PKG_BUILD_DIR)
	$(CP) ./src/* $(PKG_BUILD_DIR)/
endef

define Build/Compile
	$(MAKE) -C $(PKG_BUILD_DIR) \
		CXX="$(TARGET_CXX)" \
		CXXFLAGS="$(TARGET_CXXFLAGS)" \
		LDFLAGS="$(TARGET_LDFLAGS)" \
		LDLIBS="-lcurl -luci"
endef

define Package/tr69d/install
	$(INSTALL_DIR) $(1)/usr/sbin
	$(INSTALL_BIN) $(PKG_BUILD_DIR)/tr69d $(1)/usr/sbin/tr69d

	$(INSTALL_DIR) $(1)/etc/config
	$(INSTALL_CONF) ./files/tr69d.config $(1)/etc/config/tr69d

	$(INSTALL_DIR) $(1)/etc/init.d
	$(INSTALL_BIN) ./files/tr69d.init $(1)/etc/init.d/tr69d
endef

$(eval $(call BuildPackage,tr69d))
