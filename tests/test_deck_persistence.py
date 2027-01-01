"""Offline policy prototype. No game, loader, inventory or player files are opened."""
from dataclasses import dataclass, replace
import hashlib
import unittest


MODELS = {
    0x449A8943A9DA8B26: 0x4004CE02,
    0xDDEF8843112B2F92: 0x43E58E02,
    0xA8E5B3B75595F855: 0xA87A2B1D,
}
BED = 0x09C65B81
STOCK, WIDE = "stock", "excavator"


@dataclass(frozen=True)
class Save:
    profile: str  # verified loader-local profile, not a guessed Windows username
    slot: int
    revision: bytes  # opaque token for a confirmed revision of this slot


@dataclass(frozen=True)
class Car:
    serial: int  # stock decorator 0x45EEBD7D joined to owned item +0x5C
    uid: int  # both inventory ID words, never an entity handle
    sku: int


@dataclass(frozen=True)
class View:
    save: Save
    epoch: int  # changes on plugin handover, save load or provider replacement
    entity: tuple
    model: int
    serial: int
    inventory: tuple
    bed: int = BED
    safe: bool = True  # confirmed driver, complete reads, parked, empty and stowed

    def identity(self):
        if (not self.safe or not self.epoch or not self.entity or not self.save.profile
                or not 0 <= self.save.slot < 16 or len(self.save.revision) != 32
                or self.model not in MODELS or self.bed != BED
                or not 0 < self.serial < 0xFFFFFFFF):
            return None
        found = [v for v in self.inventory if v.serial == self.serial]
        if len(found) != 1 or found[0].sku != MODELS[self.model] or not found[0].uid:
            return None
        if sum(v.uid == found[0].uid for v in self.inventory) != 1:
            return None
        return self.save, found[0], self.model, self.bed


def restore(records, current):
    key = current.identity()
    return records.get(key) if key else None


def commit(records, before, after, choice, *, accepted, bound):
    key = before.identity()
    if (not accepted or not bound or choice not in (WIDE, STOCK) or not key
            or key != after.identity() or before.entity != after.entity
            or before.epoch != after.epoch):
        return records
    return {**records, key: choice}


def successor(records, source, target, *, verified):
    # Only a confirmed save of THIS loaded timeline can create this snapshot.
    if (not verified or not source.profile or source.profile != target.profile
            or not 0 <= target.slot < 16 or len(target.revision) != 32
            or target == source or any(k[0] == target for k in records)):
        return records
    return {**records, **{(target, *k[1:]): v for k, v in records.items() if k[0] == source}}


class TestDeckPersistencePolicy(unittest.TestCase):
    def setUp(self):
        self.a = Save("local-A", 15, hashlib.sha256(b"save-A").digest())
        self.car = Car(123, 0x2100001234, MODELS[0x449A8943A9DA8B26])
        self.other = replace(self.car, serial=124, uid=self.car.uid + 1)
        self.v = View(self.a, 12, (1, 9), 0x449A8943A9DA8B26, 123, (self.car, self.other))
        self.records = commit({}, self.v, self.v, WIDE, accepted=True, bound=True)

    def test_recreated_car_and_different_copy(self):
        rebuilt = replace(self.v, entity=(211, 5), epoch=1)
        self.assertEqual(restore(self.records, rebuilt), WIDE)
        self.assertIsNone(restore(self.records, replace(rebuilt, serial=self.other.serial)))
        changed = replace(self.car, uid=self.car.uid + 10)
        self.assertIsNone(restore(self.records, replace(rebuilt, inventory=(changed,))))

    def test_unsafe_missing_conflicting_or_wrong_bed(self):
        for fields in (dict(serial=0), dict(inventory=()), dict(safe=False), dict(bed=1),
                       dict(model=0xDDEF8843112B2F92), dict(inventory=(self.car, self.car)),
                       dict(inventory=(self.car, replace(self.other, uid=self.car.uid))),
                       dict(save=replace(self.a, profile="")), dict(save=replace(self.a, slot=16))):
            self.assertIsNone(restore(self.records, replace(self.v, **fields)))

    def test_stale_receipt_and_preview_never_commit(self):
        for fields in (dict(entity=(12, 20)), dict(epoch=13), dict(serial=self.other.serial),
                       dict(save=replace(self.a, slot=2)), dict(safe=False)):
            self.assertIs(commit(self.records, self.v, replace(self.v, **fields), STOCK,
                                 accepted=True, bound=True), self.records)
        for accepted, bound in ((False, True), (True, False), (False, False)):
            self.assertIs(commit(self.records, self.v, self.v, STOCK,
                                 accepted=accepted, bound=bound), self.records)

    def test_independent_slot_revision_and_profile(self):
        for save in (replace(self.a, slot=2), replace(self.a, profile="local-B"),
                     replace(self.a, revision=hashlib.sha256(b"new game").digest())):
            self.assertIsNone(restore(self.records, replace(self.v, save=save)))

    def test_save_as_requires_confirmation_and_preserves_source(self):
        b = replace(self.a, slot=2, revision=hashlib.sha256(b"save-as").digest())
        self.assertIs(successor(self.records, self.a, b, verified=False), self.records)
        other = replace(b, profile="local-B")
        self.assertIs(successor(self.records, self.a, other, verified=True), self.records)
        records = successor(self.records, self.a, b, verified=True)
        car_b = replace(self.v, save=b, epoch=15)
        self.assertEqual(restore(records, car_b), WIDE)
        records = commit(records, car_b, car_b, STOCK, accepted=True, bound=True)
        self.assertEqual(restore(records, car_b), STOCK)
        self.assertEqual(restore(records, self.v), WIDE)
        self.assertIs(successor(records, self.a, b, verified=True), records)

    def test_multiple_specs_and_three_models(self):
        for model, sku in MODELS.items():
            car = replace(self.car, sku=sku)
            view = replace(self.v, model=model, inventory=(car,))
            stock = commit({}, view, view, STOCK, accepted=True, bound=True)
            self.assertEqual(restore(stock, view), STOCK)
            self.assertIs(commit(stock, view, view, "unknown", accepted=True, bound=True), stock)
            wide = commit(stock, view, view, WIDE, accepted=True, bound=True)
            self.assertEqual(restore(wide, view), WIDE)


if __name__ == "__main__":
    unittest.main()
