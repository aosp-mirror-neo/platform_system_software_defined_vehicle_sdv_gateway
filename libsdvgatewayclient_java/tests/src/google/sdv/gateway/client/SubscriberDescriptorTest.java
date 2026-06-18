/*
 * Copyright (C) 2026 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
package google.sdv.gateway.client;

import static com.google.common.truth.Truth.assertThat;

import static org.junit.Assert.assertThrows;

import androidx.test.runner.AndroidJUnit4;

import com.android.sdv.sdvgrpclibrary.TirePressure;

import org.junit.Test;
import org.junit.runner.RunWith;

@RunWith(AndroidJUnit4.class)
public class SubscriberDescriptorTest {
    @Test
    public void build_throwsException_whenMessageNameHasNoDot() {
        SubscriberDescriptor.Builder<TirePressure> builder =
                new SubscriberDescriptor.Builder<TirePressure>()
                        .setTopicName("topic")
                        .setMessageName("TirePressure")
                        .setParser(TirePressure.parser());

        assertThrows(IllegalArgumentException.class, builder::build);
    }

    @Test
    public void build_throwsException_whenMessageNameStartsWithDot() {
        SubscriberDescriptor.Builder<TirePressure> builder =
                new SubscriberDescriptor.Builder<TirePressure>()
                        .setTopicName("topic")
                        .setMessageName(".TirePressure")
                        .setParser(TirePressure.parser());

        assertThrows(IllegalArgumentException.class, builder::build);
    }

    @Test
    public void build_throwsException_whenMessageNameEndsWithDot() {
        SubscriberDescriptor.Builder<TirePressure> builder =
                new SubscriberDescriptor.Builder<TirePressure>()
                        .setTopicName("topic")
                        .setMessageName("com.android.sdv.")
                        .setParser(TirePressure.parser());

        assertThrows(IllegalArgumentException.class, builder::build);
    }

    @Test
    public void build_success_withValidMessageName() {
        SubscriberDescriptor.Builder<TirePressure> builder =
                new SubscriberDescriptor.Builder<TirePressure>()
                        .setTopicName("topic")
                        .setMessageName("com.android.sdv.TirePressure")
                        .setParser(TirePressure.parser());

        SubscriberDescriptor<TirePressure> descriptor = builder.build();

        UnitType unitType = descriptor.getMessageUnitType();
        assertThat(unitType.sdvPackageName).isEqualTo("com.android.sdv");
        assertThat(unitType.typeName).isEqualTo("TirePressure");
    }
}