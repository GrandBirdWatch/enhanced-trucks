"""Build the optional Enhanced Trucks D7700 basket override from local 1.0.2.1 resources.

Pass the vicerpf extract directory and a separate empty build directory.
Use vicerpf mod check and mod pack --loose on the resulting levels.rpf tree.
Only the standard crane is targeted. Requires NumPy.
"""
from pathlib import Path
from hashlib import sha256
import struct
import argparse
import numpy as np

MODEL = 'truckbeds_utility_crane_02'
FILES = {
    '': (22960, 'cb1ee228c160ac32021ac9accf0628aba556be52b416e31dc2c9cfd9bc99a865'),
    '_mid': (46368, 'b75a02a9fc2b24e803d43c77ac7d4d59bec0ca9ac02693d0d080046c09db96e2'),
    '_hi': (36912, '3fff2cfe3de2dd22c3f79eb9b7f5fc4b175f62f430f11deb8e6d975fe914196a'),
}
# Relative to stock, X is the original long edge and Y is the short edge.
SCALE = np.array([1.5, 3.0, 1.0])


class Crane:
    def __init__(self, raw, suffix):
        self.virtual, expected = FILES[suffix]
        if sha256(raw).hexdigest() != expected:
            raise ValueError('Unsupported or already modified crane: ' + suffix)
        self.data = bytearray(raw)
        self.drawable = self.ptr(24)
        self.composite = self.ptr(self.ptr(16) + 32)
        self.poses = self.ptr(self.composite + 120)
        self.pivot = self.vec(self.poses + 4*64 + 48).astype(float)

    def read(self, off, fmt='I'):
        return struct.unpack_from('<' + fmt, self.data, off)[0]

    def ptr(self, off):
        return self.read(off, 'Q') - 0x50000000

    def gpu(self, buffer):
        return self.read(buffer + 24, 'Q') - 0x60000000 + self.virtual

    def vec(self, off, count=3):
        return np.frombuffer(self.data, '<f4', count, off)

    def sphere(self, off, lo, hi):
        self.vec(off, 4)[:] = [*((hi + lo) / 2), np.linalg.norm(hi - lo) / 2 + 0.0001]

    def meshlets(self, geo, displacement):
        # Keep the original cluster centres. Enlarge only affected culling spheres.
        a = self.gpu(self.ptr(self.ptr(geo + 64)))
        n = self.read(a, 'H')
        start = a + 12 + 16*n + 4*self.read(a + 4)
        refs = np.frombuffer(self.data, '<u2', self.read(a + 8), start)
        for i in range(n):
            rec = a + 12 + i*16
            size, radius, first = struct.unpack_from('<HeH', self.data, rec)
            ids = refs[first:first + (size & 127) + 1]
            delta = displacement[ids].max()
            if delta > 1e-5:
                struct.pack_into('<e', self.data, rec+2, radius + delta + 0.005)

    def normals(self, buf, decl, mask):
        # Transform octahedral normals by the inverse transpose of the scale.
        words = np.frombuffer(self.data, '<u4', len(mask), buf+self.read(decl+16))
        for bits in (8, 10):
            sel = mask & ((words >> 31) == int(bits == 10))
            unit = (1 << bits)-1
            a = words[sel]
            x, y = [(v & unit) * (2.0/unit) - 1 for v in (a, a >> bits)]
            z = 1 - abs(x) - abs(y)
            x = (x - np.sign(x)*np.maximum(-z, 0))/SCALE[0]
            y = (y - np.sign(y)*np.maximum(-z, 0))/SCALE[1]
            length = abs(x)+abs(y)+abs(z)
            def encode(t, other):
                u = np.where(z < 0, np.where(t < 0, -1, 1)*(length-abs(other)), t)
                return np.rint((u/length+1)*unit/2).astype(np.uint32)
            words[sel] = (a >> (2*bits) << (2*bits)) | encode(x,y) | (encode(y,x) << bits)

    def geometry(self, geo):
        vb = self.ptr(geo+8)
        buf, decl = self.gpu(vb), self.ptr(vb+64)
        assert self.read(buf+108) == 0 and self.read(decl) == 128
        count = (self.read(decl+16)-128)//8
        bone = np.frombuffer(self.data, 'u1', count, buf+self.read(decl+80))
        mask = bone == 4
        if not mask.any():
            return None

        # X occupies the high 16 bits. Y is split across two fields. Preserve Z.
        words = np.frombuffer(self.data, '<u8', count, buf + 128)
        offset, scale = self.vec(buf+96), self.vec(buf+112)
        def decode():
            x = (words >> 48)*scale[2] + offset[2]
            y = (((words >> 32 & 65535) << 8) | (words & 255))*scale[1] + offset[1]
            return np.column_stack((x, y))
        old = decode()
        target = old.copy()
        target[mask] = self.pivot[:2] + SCALE[:2]*(old[mask]-self.pivot[:2])
        origin, step = offset[2:0:-1], scale[2:0:-1]
        origin[:] = target.min(axis=0) - 1e-6
        step[:] = (target.max(axis=0) - origin) / [0xfffe, 0xfffffe]
        x, y = np.rint((target-origin)/step).astype('<u8').T
        assert x.max() <= 0xffff and y.max() <= 0xffffff
        words[:] = (words & 0xffffff00) | (x << 48) | (y & 255) | ((y >> 8) << 32)
        new = decode()
        assert np.all(abs(new-target) <= step*0.501)
        self.normals(buf, decl, mask)
        self.meshlets(geo, np.linalg.norm(new-old, axis=1))
        return new.min(axis=0), new.max(axis=0), mask.sum()

    def render(self):
        dr = self.drawable
        total = 0
        for level in range(4):
            models = self.ptr(dr + 80 + 8*level)
            if models < 0:
                continue
            assert self.read(models+8, 'H') == 1
            model = self.ptr(self.ptr(models))
            n, box = self.read(model+16, 'H'), self.ptr(model+24)
            for i in range(n):
                geom = self.ptr(self.ptr(model+8) + 8*i)
                changed = self.geometry(geom)
                if changed is None:
                    continue
                lo, hi, count = changed
                total += count
                bounds = self.vec(box + (32*(i+1) if n>1 else 0), 8)
                bounds[:2], bounds[4:6] = lo, hi
                bounds[3], bounds[7] = lo[0], hi[0]
                model_box = self.vec(box, 8)
                model_box[:2] = np.minimum(model_box[:2], lo)
                model_box[4:6] = np.maximum(model_box[4:6], hi)
                model_box[3], model_box[7] = model_box[0], model_box[4]
                self.vec(dr+48)[:2] = np.minimum(self.vec(dr+48)[:2], lo)
                self.vec(dr+64)[:2] = np.maximum(self.vec(dr+64)[:2], hi)
        assert total > 0
        self.sphere(dr+32, self.vec(dr+48), self.vec(dr+64))
        self.vec(128,4)[:] = self.vec(dr+32,4)
        return total

    def shape(self, i):
        return self.ptr(self.ptr(self.composite+112) + 8*i)

    def hull(self, t, field):
        q = np.frombuffer(self.data, '<i2', 24, self.ptr(t+field)).reshape(8,3)
        return q*self.vec(t+144) + self.vec(t+160)

    def collision(self):
        c = self.composite
        assert self.read(c+152, 'H') == 9
        for i in range(4,9):
            t = self.shape(i)
            assert self.read(t+208) == 8 and self.read(t+212) == 12
            np.testing.assert_array_equal(self.vec(self.poses + 64*i + 48), self.pivot)
            # Main and inset hulls share their quantisation scale and centre.
            original = [self.hull(t, k) for k in (176,120)]
            for field in (32,48,64,80,144,160):
                self.vec(t+field)[:] *= SCALE
            for k, before in zip((176,120), original):
                after = self.hull(t,k)
                np.testing.assert_allclose(after, before*SCALE, atol=3e-7)
                assert (after >= self.vec(t+48)).all() and (after <= self.vec(t+32)).all()
            radius = np.linalg.norm(self.hull(t,176)-self.vec(t+64), axis=1).max()
            self.vec(t+20,1)[0] = radius + self.vec(t+44,1)[0]
        # Refit the composite's compressed bounding volume hierarchy, including
        # stationary leaves, since every node uses the same X/Y quantisation.
        h = self.ptr(c+160)
        nodes = np.frombuffer(self.data,'<i2',self.read(h+88)*8,self.ptr(h+80)).reshape(-1,8)
        assert len(nodes) == 17
        limits = {}
        for idx in reversed(range(len(nodes))):
            ref, leaf = map(int,nodes[idx,6:])
            if leaf:
                t = self.shape(ref)
                pose = self.vec(self.poses+ref*64, 16).reshape(4,4)
                np.testing.assert_allclose(pose[:3,:3], np.eye(3), atol=1e-6)
                xy = pose[3,:2].astype(float)
                limits[idx] = (xy+self.vec(t+48)[:2], xy+self.vec(t+32)[:2])
            else:
                left = idx+1
                right = left+(1 if nodes[left,7] else int(nodes[left,6]))
                limits[idx] = (np.minimum(limits[left][0],limits[right][0]),
                               np.maximum(limits[left][1],limits[right][1]))
        lo, hi = limits[0]
        self.vec(c+48)[:2] = self.vec(h)[:2] = lo
        self.vec(c+32)[:2] = self.vec(h+16)[:2] = hi
        self.vec(c+64)[:2] = (hi+lo)/2
        self.vec(c+20,1)[0] = np.linalg.norm(self.vec(c+32)-self.vec(c+48))/2 + 0.0001
        centre = self.vec(h+32)[:2] = (hi+lo)/2
        step = (hi-lo)/65534
        self.vec(h+48)[:2], self.vec(h+64)[:2] = 1/step, step
        for idx, (a,b) in limits.items():
            nodes[idx,:2] = np.maximum(-32767, np.floor((a-centre)/step))
            nodes[idx,3:5] = np.minimum(32767, np.ceil((b-centre)/step))
            low, high = nodes[idx,:6].reshape(2,3)[:,:2]*self.vec(h+64)[:2] + self.vec(h+32)[:2]
            assert np.all(low <= a+1e-6) and np.all(high >= b-1e-6)
        floor = self.hull(self.shape(8),176)
        return np.ptp(floor[floor[:,2] > -0.85], axis=0)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stock', type=Path)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    for suffix in FILES:
        path, = args.stock.rglob(MODEL+suffix+'.zft')
        out = args.output / path.relative_to(args.stock)
        obj = Crane(path.read_bytes(), suffix)
        n = obj.render()
        size = obj.collision()
        np.testing.assert_allclose(size[:2], [0.903467, 0.519035] * SCALE[:2], atol=0.0003)
        out.parent.mkdir(parents=True, exist_ok=True)
        with out.open('xb') as stream:
            stream.write(obj.data)
        print(f'PASS {path.name}: {n} basket vertices, floor top {size[0]:.4f} x {size[1]:.4f} m')


if __name__ == '__main__':
    main()
