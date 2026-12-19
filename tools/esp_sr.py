"""Install only the ESP32-S3 voice front end from ESP-SR 1.6.0 (ESP-IDF 4.4)."""
import hashlib
from pathlib import Path
from urllib.request import urlopen

Import("env")

revision = "34ee0895960729a842486e8bebfd2b52006c51fe"
digests = {
    "LICENSE": "7d916fb00bc0742c47cafb0d0144b67f826d76779730b1cb8796045ea6ba1b9a",
    "include/esp32s3/dl_lib.h": "a7cbcacb957d5ddb4c8a8da8abf5552a297282dadc7aa0201cfdea74b3fe71b3",
    "include/esp32s3/dl_lib_coefgetter_if.h": "24bd85c23504c2e0d81fa7deb1328c3be0e560e7a43cddf205f7b91b9d79d414",
    "include/esp32s3/dl_lib_matrix.h": "efdc279b5e92e1824d7cefadeae0a59088ec83a5d2291cf0c615ab1640ad9184",
    "include/esp32s3/dl_lib_matrixq.h": "6426bbb51eb639b4aede6fa0a16c7808e46a1d6ac1a1f79a08139b56d99bf58c",
    "include/esp32s3/dl_lib_matrixq8.h": "ff69a2680fb5edcff252d7fbfc34ede7d42f47991b078523427eeb30ed11a57e",
    "include/esp32s3/esp_afe_config.h": "827b87a8638c79613b726f62a52157c921e1e117f794ea776ac562843ea76057",
    "include/esp32s3/esp_afe_sr_iface.h": "228ddd6c8230e349fccb93b034d9c8d083f3575ca1416dc3dc7b12ae2fc862a0",
    "include/esp32s3/esp_afe_sr_models.h": "0347ef2e0d79a3dd8945a07a933154fd0052a121a3e592fbde9f24b0185b5402",
    "include/esp32s3/esp_mn_iface.h": "0c1a087277ac9769ff09903d874253da541922c0d2e0cfedd1a280b02939b1cf",
    "include/esp32s3/esp_mn_models.h": "87de5c35fce529c735ff93b961bf1643db09647608078fc78a1ac2dfab90d97e",
    "src/include/esp_mn_speech_commands.h": "e9ad66b0d4433d5e7ee5709944261fb17e4decc8f10a754175c737b8985b8781",
    "src/esp_process_sdkconfig.c": "26ac4fe889fb028d1fd09f5b77234e296a6a33050015600f043b50dce2d66618",
    "src/include/esp_process_sdkconfig.h": "e938d7ef83f895660694d3012390a7dd34fe5fd3328a4cf857692470d1d54ce2",
    "include/esp32s3/esp_vad.h": "4a7300f71efbd35361f1afb3ec8173ff18a481fb736f701f081a300cc0260d5f",
    "include/esp32s3/esp_wn_iface.h": "ade1d875587b1b64187373c9d71f2884388c882c8b56e4bc24059e6640b64c29",
    "include/esp32s3/esp_wn_models.h": "b1679144c14f42a8e1c08e2f1940e023e85600d9efe48ea2ee26841214a9fcf9",
    "lib/esp32s3/libc_speech_features.a": "544acd5c4e1da0200b3b90981dd068ac8aee077809ba2217c6a94616cef20cde",
    "lib/esp32s3/libdl_lib.a": "d1008b6366ad463301c8ee327493de2ba646f7962b7fb6c2e6c94712390150af",
    "lib/esp32s3/libesp_audio_front_end.a": "3c2bfab7090ad729372390615be5741d0e70253c3ad318667ea00dd5fddf26ce",
    "lib/esp32s3/libesp_audio_processor.a": "40ea9b4f3c66a4c1ef5e5160aea2ba9d28d327f84348e90891aab9e1f5550d65",
    "lib/esp32s3/libhufzip.a": "f1c49e33852fa3c7420155b8ff60e55cb537048fbdd42a6da01029a0121aac90",
    "lib/esp32s3/libnsnet.a": "11b1e2f456a189573cff644eaef056b649b166bced1410403ffdc9e56795bb6d",
    "src/model_path.c": "014c93fbcf903b638ff27396249286385a7d7da38693d2136c7b682171e6b0b4",
    "src/include/model_path.h": "21c4e2d7d7b650f293e26bd7afaa0d01070b41614f3682d267639f23c6002896",
}
cache = Path(env.subst("$PROJECT_DIR")) / ".pio" / "esp-sr" / revision
for name, digest in digests.items():
    path = cache / name
    if path.exists() and hashlib.sha256(path.read_bytes()).hexdigest() == digest:
        continue
    url = f"https://raw.githubusercontent.com/espressif/esp-sr/{revision}/{name}"
    with urlopen(url, timeout=30) as response:
        data = response.read()
    if hashlib.sha256(data).hexdigest() != digest:
        raise ValueError(f"Incorrect ESP-SR checksum for {name}")
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)

env.Append(CPPPATH=[str(cache / "include/esp32s3"), str(cache / "src/include")],
           LIBPATH=[str(cache / "lib/esp32s3")],
           LIBS=["esp_audio_front_end", "esp_audio_processor", "nsnet", "dl_lib", "c_speech_features", "hufzip"])
env.BuildSources("$BUILD_DIR/esp-sr", str(cache / "src"))
