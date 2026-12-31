# fcitx5-telexkey

Bộ gõ tiếng Việt kiểu **không gạch chân** trên Linux.

## Cài đặt nhanh

Một lệnh, chạy bằng user thường (không dùng `sudo`, script tự hỏi mật khẩu khi cần):

```bash
curl -fsSL https://raw.githubusercontent.com/DuyTC1811/fcitx5-telexkey/main/install.sh | bash
```

Cài xong, **đăng xuất rồi đăng nhập lại** một lần, sau đó nhấn `Ctrl+Space` để bật/tắt tiếng Việt.

Cập nhật hoặc gỡ cài đặt:

```bash
curl -fsSL https://raw.githubusercontent.com/DuyTC1811/fcitx5-telexkey/main/install.sh | bash -s -- --update
curl -fsSL https://raw.githubusercontent.com/DuyTC1811/fcitx5-telexkey/main/install.sh | bash -s -- --uninstall
```

Hỗ trợ Debian/Ubuntu, Fedora và Arch ...

## Giấy phép

Mã nguồn mở theo giấy phép [GNU General Public License v3.0 hoặc mới hơn](LICENSE) (GPL-3.0-or-later).
