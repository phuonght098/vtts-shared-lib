SUMMARY = "VTTS packaged voice model (.vtts)"
LICENSE = "CLOSED"

DEPENDS = "vtts-pack-native"

do_install() {
    install -d ${D}${datadir}/vtts
    vtts-pack pack ${WORKDIR}/model.onnx ${WORKDIR}/model.onnx.json -o ${D}${datadir}/vtts/vi_VN-vais1000-medium.vtts
}

FILES:${PN} = "${datadir}/vtts/*"
