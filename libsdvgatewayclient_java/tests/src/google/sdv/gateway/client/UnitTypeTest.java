// Copyright 2025 Google LLC
package google.sdv.gateway.client;

import static org.junit.Assert.assertEquals;

import androidx.test.runner.AndroidJUnit4;
import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class UnitTypeTest {
  @Test
  public void toString_formatsString() throws Exception {
    var unitType = new UnitType("sdv.package.name", "serviceBundleName", "type.Name");

    assertEquals(
        unitType.toString(),
        "sdvPackageName=sdv.package.name, typeName=type.Name");
  }
}
