# telexkey

Bộ gõ tiếng Việt kiểu **không gạch chân** trên Linux.

## Cài đặt nhanh

Một lệnh, chạy bằng user thường (không dùng `sudo`, script tự hỏi mật khẩu khi cần):

```bash
curl -fsSL https://raw.githubusercontent.com/DuyTC1811/telexkey/main/install.sh | bash
```

Cài xong, **đăng xuất rồi đăng nhập lại** một lần, sau đó nhấn `Ctrl+Space` để bật/tắt tiếng Việt.

Cập nhật hoặc gỡ cài đặt:

```bash
curl -fsSL https://raw.githubusercontent.com/DuyTC1811/telexkey/main/install.sh | bash -s -- --update
curl -fsSL https://raw.githubusercontent.com/DuyTC1811/telexkey/main/install.sh | bash -s -- --uninstall
```

Hỗ trợ Debian/Ubuntu, Fedora, Arch và openSUSE ...

## Cài bằng file .deb (Debian 13, Ubuntu 24.04+, Linux Mint 22+)

Tải `telexkey_<version>_amd64.deb` ở trang [Releases](https://github.com/DuyTC1811/telexkey/releases/latest), rồi:

```bash
sudo apt install ./telexkey_*_amd64.deb
im-config -n fcitx5          # chọn Fcitx5 làm bộ gõ mặc định
```

Đăng xuất rồi đăng nhập lại, mở **Fcitx5 Configuration** và thêm **TelexKey** vào danh sách bộ gõ.

## Giấy phép

Mã nguồn mở theo giấy phép [GNU General Public License v3.0 hoặc mới hơn](LICENSE) (GPL-3.0-or-later).
