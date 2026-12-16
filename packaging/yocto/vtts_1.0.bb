SUMMARY = "VTTS shared Vietnamese TTS core library (v1)"
LICENSE = "CLOSED"

DEPENDS = "onnxruntime"
RDEPENDS:${PN} = "onnxruntime"

S = "${WORKDIR}/git"

# Khi phát hành với G2P tự viết đổi DEV_ESPEAK=0; giai đoạn dev dùng 1 + espeak-ng
EXTRA_OEMAKE = "CC='${CC}' ORT_DIR='${STAGING_DIR_TARGET}/usr' PREFIX='${prefix}' DEV_ESPEAK=1"

do_compile() {
    oe_runmake all
}

do_install() {
    install -d ${D}${libdir}/pkgconfig ${D}${includedir}
    install -m 0755 ${S}/build/${TARGET_ARCH}/libvtts.so.1 ${D}${libdir}/libvtts.so.1
    ln -sf libvtts.so.1 ${D}${libdir}/libvtts.so
    install -m 0644 ${S}/include/vtts.h ${D}${includedir}/vtts.h
    install -m 0644 ${S}/include/vtts_status.h ${D}${includedir}/vtts_status.h
    install -m 0644 ${S}/build/${TARGET_ARCH}/vtts.pc ${D}${libdir}/pkgconfig/vtts.pc
}
