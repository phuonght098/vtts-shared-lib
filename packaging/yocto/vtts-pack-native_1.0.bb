SUMMARY = "Host tool to pack ONNX + JSON into .vtts package"
LICENSE = "CLOSED"

inherit native python3native
S = "${WORKDIR}/git"

do_install() {
    install -d ${D}${bindir}
    install -m 0755 ${S}/tools/vtts_pack.py ${D}${bindir}/vtts-pack
}
