SUMMARY = "VTTS CLI (ALSA) and HTTP test server"
LICENSE = "CLOSED"

DEPENDS = "vtts alsa-lib"
RDEPENDS:${PN} = "vtts alsa-lib"

inherit systemd
SYSTEMD_SERVICE:${PN} = "vtts-httpd.service"

S = "${WORKDIR}/git"
SRC_URI += "file://vtts-httpd.service"

do_compile() {
    oe_runmake USE_ALSA=1 ORT_DIR='${STAGING_DIR_TARGET}/usr'
}

do_install() {
    install -d ${D}${bindir} ${D}${systemd_system_unitdir}
    install -m 0755 ${S}/build/${TARGET_ARCH}/vtts-cli ${D}${bindir}/vtts-cli
    install -m 0755 ${S}/build/${TARGET_ARCH}/vtts-httpd ${D}${bindir}/vtts-httpd
    install -m 0644 ${WORKDIR}/vtts-httpd.service ${D}${systemd_system_unitdir}/vtts-httpd.service
}
