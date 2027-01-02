import json
from pathlib import Path
import re
import unittest


class TestCatalog(unittest.TestCase):
    def test_language_slots_and_format_arguments(self):
        path = Path(__file__).resolve().parents[1] / "common/GameTextCatalog.inc"
        keys = set()
        for line in path.read_text(encoding="utf-8").splitlines():
            if not line.strip() or line.startswith("//"):
                continue
            key, values = line.removeprefix("ET_TEXT(").removesuffix(")").split(",", 1)
            self.assertNotIn(key, keys)
            keys.add(key)
            row = json.loads("[" + values + "]")
            self.assertEqual(len(row), 13, key)
            args = r"%[-+0-9.]*[lhz]*[diuxXfsgc]"
            for text in row:
                self.assertTrue(text.strip(), key)
                self.assertEqual(re.findall(args, text), re.findall(args, row[0]), key)
        self.assertTrue(keys)

    def test_transport_labels_fit_each_locale(self):
        root = Path(__file__).resolve().parents[1]
        catalog = {}
        for line in (root / "common/GameTextCatalog.inc").read_text(encoding="utf-8").splitlines():
            if line.startswith("ET_TEXT("):
                key, values = line[8:-1].split(",", 1)
                catalog[key] = json.loads("[" + values + "]")
        source = (root / "transport/TransportForecourt.inc").read_text(encoding="utf-8")
        def names(array):
            body = source.split(array + "[] = {", 1)[1].split("};", 1)[0]
            return re.findall(r"uiText::Id::(\w+)", body)
        shops, cars = names("deliveryShops"), names("fleet")
        self.assertEqual(len(shops), 9)
        self.assertEqual(len(cars), 5)
        for language in range(13):
            def label(key):
                return catalog[key][language]
            for key in ("Job", "Offer", "PhoneDialing", "PhoneActive", "PhoneBusy",
                        "ApproachLot", "DrivePickup", "StowLoaded", "UnhookCargo"):
                self.assertTrue(label(key))
            for key in ("DeliveryReceipt", "Partial", "Paid", "Settling"):
                self.assertNotRegex(label(key), r"[%$0-9]", key)
            for car in cars:
                for action in ("ApproachLot", "WaitCargo", "ParkCarrier", "DrivePickup", "StowLoaded",
                               "SecureCargo", "ReloadCargo", "LoadCargo", "Haul", "UnhookCargo", "Release", "ParkDrop"):
                    line = label("VehicleObjective") % (label(car), label(action))
                    self.assertIn(label(car), line)
                    self.assertLess(len(line.encode()), 256)
                for dest in shops:
                    line = label("DialogueCar") % (label(car), label(dest))
                    self.assertLess(len(line.encode()), 192)
            for origin in shops:
                for destination in shops:
                    if origin == destination:
                        continue
                    for car in cars:
                        args = (label(origin), label(destination), label(car), 9999)
                        title = label("OfferLine") % args
                        notice = label("PhoneAccepted") % args
                        self.assertIn(catalog[car][0], title)
                        self.assertIn(title, notice)
                        self.assertLess(len(title.encode("utf-8")), 160, title)
                        self.assertLess(len(notice.encode("utf-8")), 240, notice)
            if language in (8, 9, 10, 12):
                for key in shops + cars:
                    self.assertNotEqual(label(key), catalog[key][0], key)
