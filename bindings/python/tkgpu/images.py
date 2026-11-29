"""Image decoding and Pillow integration over the TKGPU RGBA host ABI.

No Tcl interpreter address is exposed or passed to Pillow's native Tk module.
"""
import base64
import binascii
import io


def _rgba(image):
    if not (0 < image.width <= 4096 and 0 < image.height <= 4096):
        raise ValueError("Photo dimensions exceed TKGPU limits")
    return image.convert("RGBA")


def decode_image(file=None, data=None):
    from PIL import Image
    if file is not None and data is not None:
        raise ValueError("Specify only one photo source")
    if file is not None:
        with Image.open(file) as image:
            return _rgba(image)
    if data is None:
        raise ValueError("Missing image source")
    if isinstance(data, str):
        data = data.encode("ascii")
    try:
        with Image.open(io.BytesIO(data)) as image:
            return _rgba(image)
    except (OSError, ValueError):
        try:
            raw = base64.b64decode(b"".join(data.split()), validate=True)
        except (ValueError, binascii.Error):
            raise ValueError("Unsupported image data")
        with Image.open(io.BytesIO(raw)) as image:
            return _rgba(image)


def install_pillow():
    """Install only for the explicitly selected independent Tkinter adapter."""
    import tkinter
    import _tkinter
    if not getattr(_tkinter, "TKGPU_HOST_ABI", None):
        raise RuntimeError("Pillow TKGPU adapter requires the independent host")
    from PIL import Image, ImageTk
    if getattr(ImageTk, "_tkgpu_direct", False):
        return

    class PhotoImage:
        def __init__(self, image=None, size=None, **kw):
            if image is None:
                image = decode_image(file=kw.pop("file", None), data=kw.pop("data", None))
            elif isinstance(image, str):
                if size is None:
                    raise ValueError("Mode requires image size")
                image = Image.new(image, size)
            rgba = _rgba(image)
            self._size = rgba.size
            kw["width"], kw["height"] = self._size
            self._photo = tkinter.PhotoImage(**kw)
            self.tk = self._photo.tk
            self.paste(rgba)

        def __str__(self):
            return str(self._photo)

        def width(self):
            return self._size[0]

        def height(self):
            return self._size[1]

        def paste(self, image):
            if image.size != self._size:
                raise ValueError("TKGPU paste requires matching image dimensions")
            rgba = image if image.mode == "RGBA" else image.convert("RGBA")
            self.tk.photo_write(str(self._photo), *self._size, rgba.tobytes())

    def getimage(photo):
        size = (photo.width(), photo.height())
        return Image.frombytes("RGBA", size, photo.tk.photo_read(str(photo), *size))

    ImageTk.PhotoImage = PhotoImage
    ImageTk.getimage = getimage
    ImageTk._tkgpu_direct = True
