# SPDX-FileCopyrightText: 2025 Agundur <info@agundur.de>
#
# SPDX-License-Identifier: GPL-2.0-only OR GPL-3.0-only OR LicenseRef-KDE-Accepted-GPL


ecm_add_qml_module(kfritzplugin
URI de.agundur.kfritz
VERSION 0.1
GENERATE_PLUGIN_SOURCE
  )
target_sources(kfritzplugin PRIVATE
    MobileProtocol.cpp
    MobileCallReceiver.cpp
    CallOsd.cpp
    StatusBar.cpp
    WanMonitor.cpp
    FritzCallMonitor.cpp
    FritzPhonebookFetcher.cpp
    FritzSOAP.cpp
    KFritzCorePlugin.cpp
    PhonebookCache.cpp
    RecentCallsModel.cpp
  )

target_link_libraries(kfritzplugin PRIVATE
    OpenSSL::Crypto
    Qt6::Concurrent
    Qt6::Core
    Qt6::Quick
    LayerShellQt::Interface
    Qt6::Qml
    Qt6::Network
    KF6::CoreAddons
    Qt6::Xml
    KF6::I18n
    KF6::Notifications
  )
if(LayerShellQt_VERSION VERSION_GREATER_EQUAL "6.6")
    target_compile_definitions(kfritzplugin PRIVATE KFRITZ_LAYERSHELL_ACTIVE_SCREEN=1)
endif()

qt_add_resources(kfritzplugin "osd"
    PREFIX "/kfritz"
    FILES OsdCard.qml
)
ecm_finalize_qml_module(kfritzplugin)
